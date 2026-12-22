// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/Library.h"
#include "library/TagReader.h"
#include "util/Apartment.h"
#include "util/File.h"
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

// Songs of a folder that could not be read this time (a share that is offline, a drive that is
// unplugged) stay as they were, so the library and its cache are not emptied. A song whose folder
// is unknown (a cache from an older version) is kept too.
std::vector<Track> TracksToKeep(const LibrarySnapshot* previous,
                                const std::unordered_set<std::string>& unread,
                                const std::unordered_set<std::string>& seen) {
  std::vector<Track> kept;
  if (previous == nullptr || unread.empty()) return kept;
  for (const Track& t : previous->tracks) {
    if (!t.folder.empty() && !unread.contains(t.folder)) continue;
    if (!seen.contains(Lower(t.path))) kept.push_back(t);
  }
  return kept;
}

}  // namespace

void Library::scanThread(bool full) {
  const ComApartment apartment;
  if (!apartment.ok()) throw std::runtime_error("cannot initialize scan apartment");
  auto const t0 = std::chrono::steady_clock::now();
  std::vector<std::string> folders;
  // What the previous scan found: the snapshot already holds every track, so it doubles as the
  // cache (no second copy of the library is kept).
  std::shared_ptr<const LibrarySnapshot> prior;
  std::shared_ptr<const LibrarySnapshot> previous;  // also held during a full rescan
  {
    std::scoped_lock const lock(m_mutex);
    folders = m_folders;
    previous = m_snapshot;
    if (!full) prior = m_snapshot;
  }
  auto const cached = [&prior](TrackId id) -> const Track* {
    return prior ? prior->find(id) : nullptr;
  };

  struct Item {
    fs::path path;
    uint64_t size{};
    int64_t mtime{};
    const std::string* folder{};
  };
  std::vector<Item> items;
  std::unordered_set<std::string> seen;
  std::unordered_set<std::string> unread;  // folders that could not be listed completely
  std::error_code ec;
  for (const std::string& folder : folders) {
    if (m_cancel) break;
    fs::path const root = PathFromUtf8(folder);
    if (!fs::exists(root, ec)) {
      unread.insert(folder);
      continue;
    }
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec),
        end;
    for (; !ec && it != end; it.increment(ec)) {
      if (m_cancel) break;
      std::error_code e2;
      if (!it->is_regular_file(e2)) continue;
      std::wstring ext = it->path().extension().wstring();
      std::ranges::transform(ext, ext.begin(),
                             [](wchar_t ch) { return static_cast<wchar_t>(towlower(ch)); });
      if (!IsScannableExtension(ext)) continue;
      Item item;
      item.path = fs::weakly_canonical(it->path(), e2);
      if (e2) continue;
      if (!seen.insert(Lower(PathToUtf8(item.path))).second) continue;
      item.size = it->file_size(e2);
      if (e2) continue;
      item.mtime = static_cast<int64_t>(it->last_write_time(e2).time_since_epoch().count());
      if (e2) continue;
      item.folder = &folder;
      items.push_back(std::move(item));
    }
    // a connection that drops part way ends the listing early
    if (ec || !fs::exists(root, ec)) unread.insert(folder);
    ec.clear();
  }
  std::vector<Track> const kept = TracksToKeep(previous.get(), unread, seen);
  previous.reset();
  m_scanTotal = static_cast<int>(items.size());

  const bool progressive = !prior || prior->tracks.empty();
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
        const Track* const c = cached(id);
        if (c != nullptr && c->sizeBytes == it.size && c->mtime == it.mtime) {
          results[i] = *c;
        } else {
          Track t;
          if (ReadTrackInfo(it.path, t, true)) {
            t.sizeBytes = it.size;
            t.mtime = it.mtime;
            t.dateAdded = (c != nullptr && c->dateAdded) ? c->dateAdded
                                                         : CreationUnixSeconds(it.path);
            if (t.dateAdded == 0)
              t.dateAdded =
                  static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                           std::chrono::system_clock::now().time_since_epoch())
                                           .count());
            results[i] = std::move(t);
          } else if (c != nullptr && !OpenFile(it.path, L"rb").file) {
            results[i] = *c;  // cannot be opened just now: keep what is known
          } else {
            Log("skipped (unreadable/unsupported): {}", PathToUtf8(it.path).c_str());
          }
          ++parsed;
        }
        if (results[i]) results[i]->folder = *it.folder;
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
    // Every partial snapshot copies and re-sorts all tracks found so far, so a big library must not
    // pay that twice a second: nothing is built when nothing new arrived, and the pause grows with
    // what a build costs (building takes at most about a tenth of the time).
    auto pause = std::chrono::milliseconds(500);
    int published = 0;
    while (!m_cancel && m_scanDone.load() < static_cast<int>(items.size())) {
      // wait in short steps so the end of the scan is noticed at once
      for (auto waited = std::chrono::milliseconds(0);
           waited < pause && !m_cancel && m_scanDone.load() < static_cast<int>(items.size());
           waited += std::chrono::milliseconds(50))
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
      int const done = m_scanDone.load();
      if (done >= static_cast<int>(items.size())) break;  // the final snapshot follows
      if (done < 48 || done == published) continue;
      auto const begin = std::chrono::steady_clock::now();
      std::vector<Track> partial = kept;
      for (size_t i = 0; i < items.size(); ++i)
        if (ready[i].load(std::memory_order_acquire) != 0) {
          const auto& result = results[i];
          if (result.has_value()) partial.push_back(result.value());
        }
      published = done;
      if (!partial.empty()) publish(BuildSnapshot(std::move(partial), ++m_version));
      auto const spent = std::chrono::steady_clock::now() - begin;
      pause = std::max(std::chrono::milliseconds(500),
                       std::chrono::duration_cast<std::chrono::milliseconds>(spent * 10));
    }
  }
  for (auto& th : pool)
    th.join();
  if (workerError) std::rethrow_exception(workerError);

  if (!m_cancel) {
    std::vector<Track> tracks = kept;
    tracks.reserve(results.size() + kept.size());
    for (auto& r : results)
      if (r) tracks.push_back(std::move(*r));
    auto const snap = BuildSnapshot(std::move(tracks), ++m_version);
    prior.reset();  // the old snapshot is no longer needed once the new one is built
    publish(snap);
    saveCache(*snap);
    auto const ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
            .count();
    Log("scan finished: {} tracks ({} parsed fresh) in {} ms", snap->tracks.size(), parsed.load(),
        static_cast<long long>(ms));
  }
}

}  // namespace vw
