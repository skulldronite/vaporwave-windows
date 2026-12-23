// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/UserData.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cstddef>

namespace vw {
namespace fs = std::filesystem;
namespace {
int64_t UnixNow() {
  using namespace std::chrono;
  return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}
}  // namespace
void UserData::toggleFavourite(TrackId id) {
  if (favourites.erase(id) == 0u) favourites.insert(id);
  markDirty();
}

uint64_t UserData::createPlaylist(const std::string& name) {
  Playlist p;
  p.id = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count());
  for (const Playlist& e : playlists)
    if (e.id == p.id) ++p.id;
  p.name = Trim(name).empty() ? Tr("New Playlist") : Trim(name);
  playlists.push_back(p);
  markDirty();
  return p.id;
}

Playlist* UserData::findPlaylist(uint64_t id) {
  auto const found = std::ranges::find(playlists, id, &Playlist::id);
  return found == playlists.end() ? nullptr : &*found;
}

namespace {

void RemoveArtFile(const std::string& path) {
  if (path.empty()) return;
  std::error_code ec;
  fs::remove(PathFromUtf8(path), ec);
}

}  // namespace

void UserData::setPlaylistImage(uint64_t id, const std::string& pngPath) {
  if (Playlist* p = findPlaylist(id)) {
    if (p->customArt != pngPath) RemoveArtFile(p->customArt);
    p->customArt = pngPath;
    p->coverTrack = 0;
    markDirty();
  }
}
void UserData::setPlaylistCover(uint64_t id, TrackId track) {
  if (Playlist* p = findPlaylist(id)) {
    RemoveArtFile(p->customArt);
    p->customArt.clear();
    p->coverTrack = track;
    markDirty();
  }
}
void UserData::clearPlaylistArt(uint64_t id) {
  if (Playlist* p = findPlaylist(id)) {
    RemoveArtFile(p->customArt);
    p->customArt.clear();
    p->coverTrack = 0;
    markDirty();
  }
}

void UserData::deletePlaylist(uint64_t id) {
  if (Playlist const* p = findPlaylist(id)) RemoveArtFile(p->customArt);
  std::erase_if(playlists, [&](const Playlist& p) { return p.id == id; });
  markDirty();
}

void UserData::renamePlaylist(uint64_t id, const std::string& name) {
  if (Playlist* p = findPlaylist(id)) {
    if (!Trim(name).empty()) p->name = Trim(name);
    markDirty();
  }
}

bool UserData::addToPlaylist(uint64_t id, TrackId track) {
  Playlist* p = findPlaylist(id);
  if (p == nullptr) return false;
  if (std::ranges::find(p->tracks, track) != p->tracks.end()) return false;
  p->tracks.push_back(track);
  markDirty();
  return true;
}

void UserData::removeFromPlaylist(uint64_t id, size_t position) {
  Playlist* p = findPlaylist(id);
  if ((p == nullptr) || position >= p->tracks.size()) return;
  if (p->coverTrack == p->tracks[position]) p->coverTrack = 0;
  p->tracks.erase(p->tracks.begin() + static_cast<std::ptrdiff_t>(position));
  markDirty();
}

void UserData::movePlaylistTrack(uint64_t id, size_t from, size_t to) {
  Playlist* p = findPlaylist(id);
  if ((p == nullptr) || from >= p->tracks.size() || to >= p->tracks.size() || from == to) return;
  TrackId const t = p->tracks[from];
  p->tracks.erase(p->tracks.begin() + static_cast<std::ptrdiff_t>(from));
  p->tracks.insert(p->tracks.begin() + static_cast<std::ptrdiff_t>(to), t);
  markDirty();
}

bool UserData::playlistNameTaken(const std::string& name) const {
  std::string const n = Lower(Trim(name));
  return std::ranges::any_of(playlists, [&](const Playlist& p) { return Lower(p.name) == n; });
}

void UserData::recordPlay(TrackId id) {
  PlayStat& s = stats[id];
  s.count++;
  s.last = UnixNow();
  markDirty();
}

void UserData::addRecent(const std::string& path, const std::string& title, uint64_t sizeBytes) {
  std::erase_if(recents, [&](const RecentFile& r) { return r.path == path; });
  RecentFile r;
  r.path = path;
  r.title = title;
  r.openedAt = UnixNow();
  r.sizeBytes = sizeBytes;
  recents.insert(recents.begin(), std::move(r));
  if (recents.size() > 20) recents.resize(20);
  markDirty();
}

void UserData::removeRecent(const std::string& path) {
  std::erase_if(recents, [&](const RecentFile& r) { return r.path == path; });
  markDirty();
}

void UserData::addSearchHistory(const std::string& query) {
  std::string const q = Trim(query);
  if (q.empty()) return;
  std::string lq = Lower(q);
  std::erase_if(searchHistory, [&](const std::string& s) { return Lower(s) == lq; });
  searchHistory.insert(searchHistory.begin(), q);
  if (searchHistory.size() > 3) searchHistory.resize(3);
  markDirty();
}

void UserData::removeSearchHistory(const std::string& query) {
  std::erase(searchHistory, query);
  markDirty();
}

std::vector<int> RecentlyAddedTracks(const LibrarySnapshot& snap, size_t limit) {
  std::vector<int> idx;
  for (int i = 0; std::cmp_less(i, snap.tracks.size()); ++i)
    if (snap.tracks[static_cast<size_t>(i)].dateAdded > 0) idx.push_back(i);
  std::ranges::stable_sort(idx, [&](int a, int b) {
    return snap.tracks[static_cast<size_t>(a)].dateAdded >
           snap.tracks[static_cast<size_t>(b)].dateAdded;
  });
  if (idx.size() > limit) idx.resize(limit);
  return idx;
}

std::vector<int> MostPlayedTracks(const LibrarySnapshot& snap, const UserData& u, size_t limit) {
  std::vector<std::pair<double, int>> v;
  for (int i = 0; std::cmp_less(i, snap.tracks.size()); ++i) {
    auto const it = u.stats.find(snap.tracks[static_cast<size_t>(i)].id);
    if (it == u.stats.end() || it->second.count <= 0) continue;
    v.emplace_back(static_cast<double>(it->second.count) *
                       std::max(1.0, snap.tracks[static_cast<size_t>(i)].durationSec),
                   i);
  }
  std::ranges::stable_sort(v, [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<int> out;
  for (size_t i = 0; i < v.size() && i < limit; ++i)
    out.push_back(v[i].second);
  return out;
}

std::vector<int> RecentlyPlayedTracks(const LibrarySnapshot& snap, const UserData& u,
                                      size_t limit) {
  std::vector<std::pair<int64_t, int>> v;
  for (int i = 0; std::cmp_less(i, snap.tracks.size()); ++i) {
    auto const it = u.stats.find(snap.tracks[static_cast<size_t>(i)].id);
    if (it == u.stats.end() || it->second.last <= 0) continue;
    v.emplace_back(it->second.last, i);
  }
  std::ranges::stable_sort(v, [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<int> out;
  for (size_t i = 0; i < v.size() && i < limit; ++i)
    out.push_back(v[i].second);
  return out;
}

}  // namespace vw
