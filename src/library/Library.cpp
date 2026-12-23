// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/Library.h"

#include "json/json.hpp"
#include "library/TagReader.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>

namespace vw {

namespace fs = std::filesystem;
using nlohmann::json;

// Cache (de)serialisation
namespace {
json TrackToJson(const Track& t) {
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
  j["r"] = t.folder;
  return j;
}

bool TrackFromJson(const json& j, Track& t) {
  try {
    t.path = j.at("p").get<std::string>();
    t.sizeBytes = j.value("s", static_cast<uint64_t>(0));
    t.mtime = j.value("m", static_cast<int64_t>(0));
    t.dateAdded = j.value("a", static_cast<int64_t>(0));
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
    t.cover.offset = j.value("co", static_cast<uint64_t>(0));
    t.cover.size = j.value("cs", static_cast<uint32_t>(0));
    t.cover.externalPath = j.value("cx", "");
    t.hasLyrics = j.value("l", false);
    t.folder = j.value("r", "");
    if (t.path.empty() || !std::isfinite(t.durationSec) || t.durationSec < 0 || t.sampleRate < 0 ||
        t.channels < 0 || t.bitDepth < 0 || t.bitrateKbps < 0)
      return false;
    t.genres.clear();
    t.id = 0;
    FinalizeTrack(t);
    return true;
  } catch (...) {
    return false;
  }
}

constexpr int kCacheVersion = 2;

}  // namespace
Library::Library() : m_snapshot(BuildSnapshot({}, 0)) {}

Library::~Library() {
  cancelScan();
  if (m_thread.joinable()) m_thread.join();
}

void Library::setFolders(std::vector<std::string> folders) {
  std::scoped_lock const lock(m_mutex);
  m_folders = std::move(folders);
}

std::shared_ptr<const LibrarySnapshot> Library::snapshot() const {
  std::scoped_lock const lock(m_mutex);
  return m_snapshot;
}

void Library::publish(std::shared_ptr<const LibrarySnapshot> s) {
  std::scoped_lock const lock(m_mutex);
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
    Log("library cache unreadable: {}", e.what());
    return;
  }
  publish(BuildSnapshot(std::move(tracks), ++m_version));
  Log("library cache loaded: {} tracks", snapshot()->tracks.size());
}

void Library::saveCache(const LibrarySnapshot& snap) {
  json j;
  j["version"] = kCacheVersion;
  json arr = json::array();
  std::ranges::transform(snap.tracks, std::back_inserter(arr),
                         [&](const Track& t) { return TrackToJson(t); });
  j["tracks"] = std::move(arr);
  fs::path const file = AppDataDir() / L"library_cache.json";
  fs::path const tmp = AppDataDir() / L"library_cache.json.tmp";
  {
    std::ofstream f(tmp, std::ios::binary);
    if (!f) return;
    f << j.dump(-1, ' ', false, json::error_handler_t::replace);
    f.flush();
    if (!f) {
      Log("cannot finish writing library cache");
      return;
    }
  }
  if (MoveFileExW(tmp.c_str(), file.c_str(), DWORD{MOVEFILE_REPLACE_EXISTING}) == 0)
    Log("cannot replace library cache: {}", GetLastError());
}

void Library::cancelScan() {
  std::scoped_lock const lock(m_mutex);
  m_rescanRequested = false;
  m_fullRequested = false;
  m_cancel = true;
}

void Library::waitForScan() {
  if (m_thread.joinable()) m_thread.join();
}

void Library::rescan(bool full) {
  std::scoped_lock const lock(m_mutex);
  if (m_scanning) {
    m_rescanRequested = true;
    m_fullRequested = m_fullRequested || full;
    m_cancel = true;
    return;
  }
  if (m_thread.joinable()) m_thread.join();
  m_scanning = true;
  m_cancel = false;
  m_scanDone = 0;
  m_scanTotal = 0;
  try {
    m_thread = std::thread([this, full] {
      bool nextFull = full;
      for (;;) {
        try {
          scanThread(nextFull);
        } catch (const std::exception& error) {
          Log("library scan failed: {}", error.what());
        }
        std::scoped_lock const nextLock(m_mutex);
        if (!m_rescanRequested) {
          m_scanning = false;
          break;
        }
        nextFull = m_fullRequested;
        m_rescanRequested = m_fullRequested = false;
        m_cancel = false;
        m_scanDone = 0;
        m_scanTotal = 0;
      }
    });
  } catch (...) {
    m_scanning = false;
    throw;
  }
}

bool Library::openExternal(const std::string& path, Track& out) {
  Track t;
  if (!ReadTrackInfo(PathFromUtf8(path), t)) return false;
  t.fromLibrary = false;
  {
    std::scoped_lock const lock(m_mutex);
    // A file that is already part of the library resolves to the library's entry.
    if (m_snapshot) {
      if (const Track* lt = m_snapshot->find(t.id)) {
        out = *lt;
        return true;
      }
    }
    m_external[t.id] = t;
  }
  out = std::move(t);
  return true;
}

bool Library::resolve(TrackId id, Track& out) const {
  std::scoped_lock const lock(m_mutex);
  if (m_snapshot) {
    if (const Track* t = m_snapshot->find(id)) {
      out = *t;
      return true;
    }
  }
  auto const it = m_external.find(id);
  if (it == m_external.end()) return false;
  out = it->second;
  return true;
}

void Library::forgetDeletedTrack(TrackId id) {
  {
    std::scoped_lock const lock(m_mutex);
    m_external.erase(id);
    if (m_snapshot && (m_snapshot->find(id) != nullptr)) {
      auto tracks = m_snapshot->tracks;
      std::erase_if(tracks, [id](const Track& track) { return track.id == id; });
      m_snapshot = BuildSnapshot(std::move(tracks), ++m_version);
    }
  }
  rescan(false);
}

void Library::metadataChanged(const Track& track) {
  {
    std::scoped_lock const lock(m_mutex);
    if (m_external.contains(track.id)) m_external[track.id] = track;
    if (m_snapshot && (m_snapshot->find(track.id) != nullptr)) {
      auto tracks = m_snapshot->tracks;
      std::ranges::replace_if(
          tracks, [&](const Track& item) { return item.id == track.id; }, track);
      m_snapshot = BuildSnapshot(std::move(tracks), ++m_version);
    }
  }
  rescan(false);  // supersede an in-flight scan that may have seen the old file
}

}  // namespace vw
