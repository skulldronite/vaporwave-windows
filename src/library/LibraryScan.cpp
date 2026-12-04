#include "library/Library.h"
#include "library/TagReader.h"
#include "util/Apartment.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <optional>
#include <stdexcept>
#include <unordered_set>

namespace vw {
namespace fs = std::filesystem;

namespace {

int64_t CreationUnixSeconds(const fs::path& p) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d) == 0) return 0;
    ULARGE_INTEGER u;
    u.LowPart = d.ftCreationTime.dwLowDateTime;
    u.HighPart = d.ftCreationTime.dwHighDateTime;
    // FILETIME is 100ns since 1601.
    return static_cast<int64_t>(u.QuadPart / 10000000ULL) - 11644473600LL;
}

}  // namespace

void Library::scanThread(bool full) {
    const ComApartment apartment;
    if (!apartment.ok()) throw std::runtime_error("cannot initialize scan apartment");
    auto const t0 = std::chrono::steady_clock::now();
    std::vector<std::string> folders;
    std::unordered_map<TrackId, Track> cache;
    {
        std::scoped_lock const lock(m_mutex);
        folders = m_folders;
        if (!full) cache = m_cache;
    }

    struct Item {
        fs::path path;
        uint64_t size{};
        int64_t mtime{};
    };
    std::vector<Item> items;
    std::unordered_set<std::string> seen;
    std::error_code ec;
    for (const std::string& folder : folders) {
        if (m_cancel) break;
        fs::path const root = PathFromUtf8(folder);
        if (!fs::exists(root, ec)) continue;
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            if (m_cancel) break;
            std::error_code e2;
            if (!it->is_regular_file(e2)) continue;
            std::wstring ext = it->path().extension().wstring();
            for (auto& c : ext)
                c = static_cast<wchar_t>(towlower(c));
            if (!IsScannableExtension(ext)) continue;
            Item item;
            item.path = fs::weakly_canonical(it->path(), e2);
            if (e2) continue;
            if (!seen.insert(Lower(PathToUtf8(item.path))).second) continue;
            item.size = it->file_size(e2);
            if (e2) continue;
            item.mtime = static_cast<int64_t>(it->last_write_time(e2).time_since_epoch().count());
            if (e2) continue;
            items.push_back(std::move(item));
        }
        ec.clear();
    }
    m_scanTotal = static_cast<int>(items.size());

    const bool progressive = cache.empty();
    std::vector<std::optional<Track>> results(items.size());
    auto ready = std::make_unique<std::atomic<uint8_t>[]>(items.size());
    for (size_t i = 0; i < items.size(); ++i)
        ready[i].store(0);
    std::atomic<size_t> next{0};
    std::atomic<int> parsed{0};
    std::exception_ptr workerError;
    std::mutex errorMutex;

    auto const worker = [&] {
        try {
            const ComApartment workerApartment;
            if (!workerApartment.ok()) throw std::runtime_error("cannot initialize tag-reader apartment");
            for (;;) {
                if (m_cancel) break;
                size_t const i = next.fetch_add(1);
                if (i >= items.size()) break;
                const Item& it = items[i];
                TrackId const id = Fnv1a64(Lower(PathToUtf8(it.path)));
                auto const c = cache.find(id);
                if (c != cache.end() && c->second.sizeBytes == it.size && c->second.mtime == it.mtime) {
                    results[i] = c->second;
                } else {
                    Track t;
                    if (ReadTrackInfo(it.path, t)) {
                        t.sizeBytes = it.size;
                        t.mtime = it.mtime;
                        t.dateAdded = (c != cache.end() && c->second.dateAdded) ? c->second.dateAdded
                                                                                : CreationUnixSeconds(it.path);
                        if (t.dateAdded == 0)
                            t.dateAdded = static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                                                   std::chrono::system_clock::now().time_since_epoch())
                                                                   .count());
                        results[i] = std::move(t);
                    } else {
                        Log("skipped (unreadable/unsupported): {}", PathToUtf8(it.path).c_str());
                    }
                    ++parsed;
                }
                ready[i].store(1, std::memory_order_release);
                ++m_scanDone;
            }
        } catch (...) {
            std::scoped_lock const errorLock(errorMutex);
            if (!workerError) workerError = std::current_exception();
            m_cancel = true;
        }
    };

    unsigned const hw = std::max(1u, std::thread::hardware_concurrency());
    unsigned const nthreads = std::min(hw, 4u);
    std::vector<std::jthread> pool;
    pool.reserve(nthreads);
    for (unsigned i = 0; i < nthreads; ++i)
        pool.emplace_back(worker);

    // First run (no cache): show tracks as they are found. Done from this thread only; a slot is read
    // only after its worker flagged it ready.
    if (progressive) {
        while (!m_cancel && m_scanDone.load() < static_cast<int>(items.size())) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            if (m_scanDone.load() < 48) continue;
            std::vector<Track> partial;
            for (size_t i = 0; i < items.size(); ++i)
                if (ready[i].load(std::memory_order_acquire) != 0) {
                    const auto& result = results[i];
                    if (result.has_value()) partial.push_back(result.value());
                }
            if (!partial.empty()) publish(BuildSnapshot(std::move(partial), ++m_version));
        }
    }
    for (auto& th : pool)
        th.join();
    if (workerError) std::rethrow_exception(workerError);

    if (!m_cancel) {
        std::vector<Track> tracks;
        tracks.reserve(results.size());
        for (auto& r : results)
            if (r) tracks.push_back(std::move(*r));
        auto const snap = BuildSnapshot(std::move(tracks), ++m_version);
        {
            std::scoped_lock const lock(m_mutex);
            m_cache.clear();
            for (const Track& t : snap->tracks)
                m_cache[t.id] = t;
            m_snapshot = snap;
        }
        saveCache(*snap);
        auto const ms =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        Log("scan finished: {} tracks ({} parsed fresh) in {} ms", snap->tracks.size(), parsed.load(),
            static_cast<long long>(ms));
    }
}

}  // namespace vw
