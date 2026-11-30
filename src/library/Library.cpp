#include "library/Library.h"

#include "json/json.hpp"
#include "library/TagReader.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <optional>

namespace vw {

namespace fs = std::filesystem;
using json = nlohmann::json;

// -------------------------------------------------------------------------------------------------
// Snapshot building
// -------------------------------------------------------------------------------------------------
static int PickCover(const std::vector<Track>& tracks, const std::vector<int>& idx) {
    int best = -1;
    for (int i : idx) {
        const Track& t = tracks[(size_t)i];
        if (!t.cover.valid()) continue;
        if (best < 0 ||
            (t.trackNo > 0 && (tracks[(size_t)best].trackNo == 0 || t.trackNo < tracks[(size_t)best].trackNo)))
            best = i;
    }
    return best;
}

std::shared_ptr<LibrarySnapshot> BuildSnapshot(std::vector<Track> tracks, uint64_t version) {
    auto snap = std::make_shared<LibrarySnapshot>();
    snap->version = version;
    snap->tracks = std::move(tracks);
    auto& T = snap->tracks;
    std::sort(T.begin(), T.end(), [](const Track& a, const Track& b) { return a.path < b.path; });
    snap->byId.reserve(T.size());
    for (size_t i = 0; i < T.size(); ++i)
        snap->byId[T[i].id] = (int)i;

    std::unordered_map<std::string, int> albumIdx, artistIdx, genreIdx;
    for (int i = 0; i < (int)T.size(); ++i) {
        const Track& t = T[(size_t)i];
        // Album
        auto ai = albumIdx.find(t.albumKey);
        if (ai == albumIdx.end()) {
            AlbumInfo a;
            a.name = t.album;
            a.artist = t.albumArtist.empty() ? t.primaryArtist : t.albumArtist;
            albumIdx[t.albumKey] = (int)snap->albums.size();
            snap->albums.push_back(std::move(a));
            ai = albumIdx.find(t.albumKey);
        }
        AlbumInfo& A = snap->albums[(size_t)ai->second];
        A.tracks.push_back(i);
        A.duration += t.durationSec;
        A.latestAdded = std::max(A.latestAdded, t.dateAdded);
        if (A.year == 0 && t.year > 0) A.year = t.year;
        // Artist
        std::string akey = Lower(t.primaryArtist);
        auto ri = artistIdx.find(akey);
        if (ri == artistIdx.end()) {
            ArtistInfo r;
            r.name = t.primaryArtist;
            artistIdx[akey] = (int)snap->artists.size();
            snap->artists.push_back(std::move(r));
            ri = artistIdx.find(akey);
        }
        ArtistInfo& R = snap->artists[(size_t)ri->second];
        R.tracks.push_back(i);
        R.latestAdded = std::max(R.latestAdded, t.dateAdded);
        // Genres
        for (const std::string& g : t.genres) {
            std::string gkey = Lower(g);
            auto gi = genreIdx.find(gkey);
            if (gi == genreIdx.end()) {
                GenreInfo gi2;
                gi2.name = g;
                genreIdx[gkey] = (int)snap->genres.size();
                snap->genres.push_back(std::move(gi2));
                gi = genreIdx.find(gkey);
            }
            GenreInfo& G = snap->genres[(size_t)gi->second];
            G.tracks.push_back(i);
            G.latestAdded = std::max(G.latestAdded, t.dateAdded);
        }
    }
    // Album artist: "Various Artists" when the tracks of one album have several different artists.
    for (auto& a : snap->albums) {
        a.coverTrack = PickCover(T, a.tracks);
        if (!T[(size_t)a.tracks[0]].albumArtist.empty()) continue;
        std::string first = Lower(T[(size_t)a.tracks[0]].primaryArtist);
        for (int ti : a.tracks)
            if (Lower(T[(size_t)ti].primaryArtist) != first) {
                a.artist = "Various Artists";
                break;
            }
    }
    for (auto& r : snap->artists) {
        r.coverTrack = PickCover(T, r.tracks);
        std::map<std::string, int> albums;
        for (int ti : r.tracks)
            albums[T[(size_t)ti].albumKey] = 1;
        r.albumCount = (int)albums.size();
    }
    for (auto& g : snap->genres)
        g.coverTrack = PickCover(T, g.tracks);

    auto byName = [](const auto& a, const auto& b) { return CompareNoCase(a.name, b.name) < 0; };
    std::sort(snap->albums.begin(), snap->albums.end(), byName);
    std::sort(snap->artists.begin(), snap->artists.end(), byName);
    std::sort(snap->genres.begin(), snap->genres.end(), byName);
    return snap;
}

// -------------------------------------------------------------------------------------------------
// Cache (de)serialisation
// -------------------------------------------------------------------------------------------------
static json TrackToJson(const Track& t) {
    json j;
    j["p"] = t.path;
    j["s"] = t.sizeBytes;
    j["m"] = t.mtime;
    j["a"] = t.dateAdded;
    j["ti"] = t.title;
    j["ar"] = t.artist;
    j["aa"] = t.albumArtist;
    j["al"] = t.album;
    j["g"] = t.genreRaw;
    j["y"] = t.year;
    j["tn"] = t.trackNo;
    j["dn"] = t.discNo;
    j["d"] = t.durationSec;
    j["f"] = t.format;
    j["sr"] = t.sampleRate;
    j["bd"] = t.bitDepth;
    j["ch"] = t.channels;
    j["br"] = t.bitrateKbps;
    j["co"] = t.cover.offset;
    j["cs"] = t.cover.size;
    j["cx"] = t.cover.externalPath;
    j["l"] = t.hasLyrics;
    return j;
}

static bool TrackFromJson(const json& j, Track& t) {
    try {
        t.path = j.at("p").get<std::string>();
        t.sizeBytes = j.value("s", (uint64_t)0);
        t.mtime = j.value("m", (int64_t)0);
        t.dateAdded = j.value("a", (int64_t)0);
        t.title = j.value("ti", "");
        t.artist = j.value("ar", "");
        t.albumArtist = j.value("aa", "");
        t.album = j.value("al", "");
        t.genreRaw = j.value("g", "");
        t.year = j.value("y", 0);
        t.trackNo = j.value("tn", 0);
        t.discNo = j.value("dn", 0);
        t.durationSec = j.value("d", 0.0);
        t.format = j.value("f", "AUDIO");
        t.sampleRate = j.value("sr", 0);
        t.bitDepth = j.value("bd", 0);
        t.channels = j.value("ch", 0);
        t.bitrateKbps = j.value("br", 0);
        t.cover.offset = j.value("co", (uint64_t)0);
        t.cover.size = j.value("cs", (uint32_t)0);
        t.cover.externalPath = j.value("cx", "");
        t.hasLyrics = j.value("l", false);
        t.genres.clear();
        t.id = 0;
        FinalizeTrack(t);
        return true;
    } catch (...) {
        return false;
    }
}

static const int kCacheVersion = 2;

// -------------------------------------------------------------------------------------------------
Library::Library() {
    m_snapshot = BuildSnapshot({}, 0);
}

Library::~Library() {
    cancelScan();
    if (m_thread.joinable()) m_thread.join();
}

void Library::setFolders(std::vector<std::string> folders) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_folders = std::move(folders);
}

std::vector<std::string> Library::folders() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_folders;
}

std::shared_ptr<const LibrarySnapshot> Library::snapshot() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_snapshot;
}

void Library::publish(std::shared_ptr<const LibrarySnapshot> s) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_snapshot = std::move(s);
}

void Library::loadCache() {
    std::ifstream f(AppDataDir() / L"library_cache.json", std::ios::binary);
    if (!f) return;
    std::vector<Track> tracks;
    try {
        json j = json::parse(f);
        if (j.value("version", 0) != kCacheVersion) return;
        for (const auto& e : j.at("tracks")) {
            Track t;
            if (TrackFromJson(e, t)) tracks.push_back(std::move(t));
        }
    } catch (const std::exception& e) {
        Log("library cache unreadable: %s", e.what());
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_cache.clear();
        for (auto& t : tracks)
            m_cache[t.id] = t;
    }
    publish(BuildSnapshot(std::move(tracks), ++m_version));
    Log("library cache loaded: %zu tracks", snapshot()->tracks.size());
}

void Library::saveCache(const LibrarySnapshot& snap) {
    json j;
    j["version"] = kCacheVersion;
    json arr = json::array();
    for (const Track& t : snap.tracks)
        arr.push_back(TrackToJson(t));
    j["tracks"] = std::move(arr);
    fs::path file = AppDataDir() / L"library_cache.json";
    fs::path tmp = AppDataDir() / L"library_cache.json.tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return;
        f << j.dump();
    }
    MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
}

void Library::cancelScan() {
    m_cancel = true;
}

void Library::waitForScan() {
    if (m_thread.joinable()) m_thread.join();
}

void Library::rescan(bool full) {
    if (m_scanning.exchange(true)) return;
    if (m_thread.joinable()) m_thread.join();
    m_cancel = false;
    m_scanDone = 0;
    m_scanTotal = 0;
    m_thread = std::thread([this, full] { scanThread(full); });
}

static int64_t CreationUnixSeconds(const fs::path& p) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return 0;
    ULARGE_INTEGER u;
    u.LowPart = d.ftCreationTime.dwLowDateTime;
    u.HighPart = d.ftCreationTime.dwHighDateTime;
    // FILETIME is 100ns since 1601.
    return (int64_t)(u.QuadPart / 10000000ULL) - 11644473600LL;
}

void Library::scanThread(bool full) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::string> folders;
    std::unordered_map<TrackId, Track> cache;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        folders = m_folders;
        if (!full) cache = m_cache;
    }

    struct Item {
        fs::path path;
        uint64_t size;
        int64_t mtime;
    };
    std::vector<Item> items;
    std::error_code ec;
    for (const std::string& folder : folders) {
        fs::path root = PathFromUtf8(folder);
        if (!fs::exists(root, ec)) continue;
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            if (m_cancel) break;
            std::error_code e2;
            if (!it->is_regular_file(e2)) continue;
            std::wstring ext = it->path().extension().wstring();
            for (auto& c : ext)
                c = (wchar_t)towlower(c);
            if (!IsScannableExtension(ext)) continue;
            Item item;
            item.path = it->path();
            item.size = it->file_size(e2);
            item.mtime = (int64_t)it->last_write_time(e2).time_since_epoch().count();
            items.push_back(std::move(item));
        }
        ec.clear();
    }
    m_scanTotal = (int)items.size();

    const bool progressive = cache.empty();
    std::vector<std::optional<Track>> results(items.size());
    std::unique_ptr<std::atomic<uint8_t>[]> ready(new std::atomic<uint8_t>[items.size() ? items.size() : 1]);
    for (size_t i = 0; i < items.size(); ++i)
        ready[i].store(0);
    std::atomic<size_t> next{0};
    std::atomic<int> parsed{0};

    auto worker = [&] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        for (;;) {
            if (m_cancel) break;
            size_t i = next.fetch_add(1);
            if (i >= items.size()) break;
            const Item& it = items[i];
            TrackId id = Fnv1a64(Lower(PathToUtf8(it.path)));
            auto c = cache.find(id);
            if (c != cache.end() && c->second.sizeBytes == it.size && c->second.mtime == it.mtime) {
                results[i] = c->second;
            } else {
                Track t;
                if (ReadTrackInfo(it.path, t)) {
                    t.sizeBytes = it.size;
                    t.mtime = it.mtime;
                    t.dateAdded =
                        (c != cache.end() && c->second.dateAdded) ? c->second.dateAdded : CreationUnixSeconds(it.path);
                    if (t.dateAdded == 0)
                        t.dateAdded = (int64_t)std::chrono::duration_cast<std::chrono::seconds>(
                                          std::chrono::system_clock::now().time_since_epoch())
                                          .count();
                    results[i] = std::move(t);
                } else {
                    Log("skipped (unreadable/unsupported): %s", PathToUtf8(it.path).c_str());
                }
                ++parsed;
            }
            ready[i].store(1, std::memory_order_release);
            ++m_scanDone;
        }
        CoUninitialize();
    };

    unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    unsigned nthreads = std::min(hw, 4u);
    std::vector<std::thread> pool;
    for (unsigned i = 0; i < nthreads; ++i)
        pool.emplace_back(worker);

    // First run (no cache): show tracks as they are found. Done from this thread only; a slot is read
    // only after its worker flagged it ready.
    if (progressive) {
        while (!m_cancel && m_scanDone.load() < (int)items.size()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            if (m_scanDone.load() < 48) continue;
            std::vector<Track> partial;
            for (size_t i = 0; i < items.size(); ++i)
                if (ready[i].load(std::memory_order_acquire) && results[i]) partial.push_back(*results[i]);
            if (!partial.empty()) publish(BuildSnapshot(std::move(partial), ++m_version));
        }
    }
    for (auto& th : pool)
        th.join();

    if (!m_cancel) {
        std::vector<Track> tracks;
        tracks.reserve(results.size());
        for (auto& r : results)
            if (r) tracks.push_back(std::move(*r));
        auto snap = BuildSnapshot(std::move(tracks), ++m_version);
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_cache.clear();
            for (const Track& t : snap->tracks)
                m_cache[t.id] = t;
            m_snapshot = snap;
        }
        saveCache(*snap);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        Log("scan finished: %zu tracks (%d parsed fresh) in %lld ms", snap->tracks.size(), parsed.load(),
            (long long)ms);
    }
    CoUninitialize();
    m_scanning = false;
}

bool Library::openExternal(const std::string& path, Track& out) {
    Track t;
    if (!ReadTrackInfo(PathFromUtf8(path), t)) return false;
    t.fromLibrary = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        // A file that is already part of the library resolves to the library's entry.
        if (m_snapshot) {
            if (const Track* lt = m_snapshot->find(t.id)) {
                out = *lt;
                return true;
            }
        }
        m_external[t.id] = t;
    }
    out = t;
    return true;
}

bool Library::resolve(TrackId id, Track& out) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_snapshot) {
        if (const Track* t = m_snapshot->find(id)) {
            out = *t;
            return true;
        }
    }
    auto it = m_external.find(id);
    if (it == m_external.end()) return false;
    out = it->second;
    return true;
}

}  // namespace vw
