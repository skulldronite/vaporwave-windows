// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/AudioHash.h"
#include "library/Backup.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <unordered_map>

namespace vw {
namespace fs = std::filesystem;
namespace {

constexpr uintmax_t kLargestPicture = 32u << 20U;

std::string ReadPicture(const std::string& path) {
  if (path.empty()) return {};
  fs::path const file = PathFromUtf8(path);
  std::error_code ec;
  if (fs::file_size(file, ec) > kLargestPicture || ec) return {};
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string FileName(const std::string& path) {
  return Lower(Narrow(PathFromUtf8(path).filename().wstring()));
}

}  // namespace

void CaptureBackup(const UserData& user, const LibrarySnapshot& library, Backup& out) {
  Settings const& s = user.settings;
  out.settings = CaptureSettings(s);
  out.folders = s.folders;
  out.eqPresets = s.eqPresets;
  out.favourites = user.favourites;
  for (auto const& p : user.playlists)
    out.playlists.push_back({.name = p.name,
                             .tracks = p.tracks,
                             .coverTrack = p.coverTrack,
                             .picture = ReadPicture(p.customArt)});
  out.stats.insert(user.stats.begin(), user.stats.end());
  out.recents = user.recents;
  out.searchHistory = user.searchHistory;

  std::set<TrackId> used = out.favourites;
  for (auto const& p : out.playlists) {
    used.insert(p.tracks.begin(), p.tracks.end());
    if (p.coverTrack != 0) used.insert(p.coverTrack);
  }
  for (auto const& [id, stat] : out.stats)
    used.insert(id);
  for (auto const& track : library.tracks)
    if (used.contains(track.id))
      out.songs[track.id] = {.path = track.path,
                             .hash = AudioFingerprint(PathFromUtf8(track.path)),
                             .seconds = track.durationSec};
}

namespace {

// Finds a song of the backup in this library: same place, then same audio, then same file name.
class Finder {
 public:
  explicit Finder(const LibrarySnapshot& library) : m_library(&library) {
    for (auto const& t : library.tracks) {
      m_byPath.emplace(Lower(t.path), t.id);
      m_byName.emplace(FileName(t.path), &t);
    }
  }
  TrackId find(const SongInfo& song) {
    if (auto const at = m_byPath.find(Lower(song.path)); at != m_byPath.end()) return at->second;
    if (!song.hash.empty()) {
      // only songs of about the same length are read, so a big library is not hashed whole
      auto const same = std::ranges::find_if(m_library->tracks, [&](const Track& t) {
        return std::abs(t.durationSec - song.seconds) < 2 && hashOf(t) == song.hash;
      });
      if (same != m_library->tracks.end()) return same->id;
    }
    auto [from, to] = m_byName.equal_range(FileName(song.path));
    for (; from != to; ++from)
      if (std::abs(from->second->durationSec - song.seconds) < 1) return from->second->id;
    return 0;
  }

 private:
  const std::string& hashOf(const Track& t) {
    auto const found = m_hashes.find(t.id);
    if (found != m_hashes.end()) return found->second;
    return m_hashes.emplace(t.id, AudioFingerprint(PathFromUtf8(t.path))).first->second;
  }
  const LibrarySnapshot* m_library;
  std::unordered_map<std::string, TrackId> m_byPath;
  std::unordered_multimap<std::string, const Track*> m_byName;
  std::unordered_map<TrackId, std::string> m_hashes;
};

}  // namespace

size_t ResolveSongs(Backup& backup, const LibrarySnapshot& library) {
  Finder finder(library);
  std::unordered_map<TrackId, TrackId> moved;
  std::map<TrackId, SongInfo> songs;
  size_t missing = 0;
  for (auto const& [id, info] : backup.songs) {
    TrackId const found = finder.find(info);
    if (found == 0) ++missing;  // kept as it is: it works again if the file turns up there
    if (found != 0 && found != id) moved.emplace(id, found);
    songs.emplace(found != 0 ? found : id, info);
  }
  backup.songs = std::move(songs);
  auto const to = [&moved](TrackId id) {
    auto const at = moved.find(id);
    return at == moved.end() ? id : at->second;
  };
  std::set<TrackId> favourites;
  std::ranges::transform(backup.favourites, std::inserter(favourites, favourites.end()), to);
  backup.favourites = std::move(favourites);
  for (auto& p : backup.playlists) {
    std::ranges::transform(p.tracks, p.tracks.begin(), to);
    p.coverTrack = to(p.coverTrack);
  }
  std::map<TrackId, PlayStat> stats;
  for (auto const& [id, stat] : backup.stats) {
    PlayStat& s = stats[to(id)];
    s = {.count = std::max(s.count, stat.count), .last = std::max(s.last, stat.last)};
  }
  backup.stats = std::move(stats);
  return missing;
}

void ApplyBackup(UserData& user, const Backup& backup, const fs::path& artDir) {
  Settings next;
  // where this PC was in its own music is not part of a backup
  next.lastTrackId = user.settings.lastTrackId;
  next.lastPositionSec = user.settings.lastPositionSec;
  next.lastTrackPath = user.settings.lastTrackPath;
  for (auto const& [name, value] : backup.settings)
    ApplySetting(next, name, value);
  next.folders = backup.folders;
  next.eqPresets = backup.eqPresets;
  if (next.eqPresets.size() > 24) next.eqPresets.resize(24);
  user.settings = std::move(next);
  user.favourites = backup.favourites;
  user.stats.clear();
  user.stats.insert(backup.stats.begin(), backup.stats.end());
  user.recents = backup.recents;
  user.searchHistory = backup.searchHistory;
  // the old pictures are in the safety copy; keeping the files would only pile them up
  for (auto const& p : user.playlists) {
    std::error_code ec;
    if (PathFromUtf8(p.customArt).parent_path() == artDir)
      fs::remove(PathFromUtf8(p.customArt), ec);
  }
  user.playlists.clear();
  for (auto const& p : backup.playlists) {
    uint64_t const id = user.createPlaylist(p.name);
    Playlist* const made = user.findPlaylist(id);
    made->tracks = p.tracks;
    made->coverTrack = p.coverTrack;
    if (p.picture.empty()) continue;
    std::error_code ec;
    fs::create_directories(artDir, ec);
    fs::path const file = artDir / (L"restored-" + std::to_wstring(id) + L".png");
    std::ofstream out(file, std::ios::binary);
    out.write(p.picture.data(), static_cast<std::streamsize>(p.picture.size()));
    if (out) made->customArt = Narrow(file.wstring());
  }
  user.markDirty();
}

}  // namespace vw
