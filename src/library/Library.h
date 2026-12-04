#pragma once
#include "library/Track.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

namespace vw {

struct AlbumInfo {
    std::string name;
    std::string artist;
    int year = 0;
    std::vector<int> tracks;  // indices into LibrarySnapshot::tracks
    double duration = 0;
    int64_t latestAdded = 0;
    int coverTrack = -1;
};

struct ArtistInfo {
    std::string name;
    std::vector<int> tracks;
    int albumCount = 0;
    int64_t latestAdded = 0;
    int coverTrack = -1;
};

struct GenreInfo {
    std::string name;
    std::vector<int> tracks;
    int64_t latestAdded = 0;
    int coverTrack = -1;
};

// An immutable picture of the library. The scanner builds a new one and swaps it in, so the UI can
// keep using the one it grabbed for the current frame without any locking.
struct LibrarySnapshot {
    std::vector<Track> tracks;
    std::unordered_map<TrackId, int> byId;
    std::vector<AlbumInfo> albums;    // sorted by name
    std::vector<ArtistInfo> artists;  // sorted by name
    std::vector<GenreInfo> genres;    // sorted by name
    uint64_t version = 0;

    [[nodiscard]] int indexOf(TrackId id) const {
        auto const it = byId.find(id);
        return it == byId.end() ? -1 : it->second;
    }
    [[nodiscard]] const Track* find(TrackId id) const {
        int const i = indexOf(id);
        return i < 0 ? nullptr : &tracks[static_cast<size_t>(i)];
    }
};

std::shared_ptr<LibrarySnapshot> BuildSnapshot(std::vector<Track> tracks, uint64_t version);

class Library {
public:
    Library();
    ~Library();
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;
    Library(Library&&) = delete;
    Library& operator=(Library&&) = delete;

    // Folders watched for music. Changing them does not scan by itself; call rescan().
    void setFolders(std::vector<std::string> folders);
    std::vector<std::string> folders() const;

    // Loads the cache from disk so the library is available instantly at start-up.
    void loadCache();

    // Starts a scan, or supersedes a running scan with one for the latest folders. Full requests are retained.
    void rescan(bool full = false);
    void cancelScan();

    bool scanning() const { return m_scanning.load(); }
    int scanTotal() const { return m_scanTotal.load(); }
    int scanDone() const { return m_scanDone.load(); }

    std::shared_ptr<const LibrarySnapshot> snapshot() const;

    // A file opened directly (drag & drop / "Open file"): parsed but kept out of the library.
    bool openExternal(const std::string& path, Track& out);
    // Finds a track by id in the library or among the externally opened ones.
    bool resolve(TrackId id, Track& out) const;

    // Called by tests to wait for a running scan.
    void waitForScan();

private:
    void scanThread(bool full);
    static void saveCache(const LibrarySnapshot& snap);
    void publish(std::shared_ptr<const LibrarySnapshot> s);

    mutable std::mutex m_mutex;
    std::shared_ptr<const LibrarySnapshot> m_snapshot;
    std::vector<std::string> m_folders;
    std::unordered_map<TrackId, Track> m_cache;  // previous scan results (path hash -> track)
    std::unordered_map<TrackId, Track> m_external;

    std::thread m_thread;
    bool m_rescanRequested = false, m_fullRequested = false;  // protected by m_mutex
    std::atomic<bool> m_scanning{false};
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_scanTotal{0};
    std::atomic<int> m_scanDone{0};
    std::atomic<uint64_t> m_version{0};
};

}  // namespace vw
