// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// The backup file. It is written to be read by people: <Volume>85</Volume>.
#include "library/Backup.h"
#include "util/Text.h"
#include "util/XmlTree.h"

#include <charconv>

namespace vw {
namespace {

constexpr const char* kRoot = "VaporwaveBackup";

XmlNode& Child(XmlNode& parent, std::string name, std::string text = {}) {
  parent.children.push_back(
      {.name = std::move(name), .attributes = {}, .text = std::move(text), .children = {}});
  return parent.children.back();
}

template <class T>
T Number(const std::string& text) {
  T value{};
  std::from_chars(text.data(), text.data() + text.size(), value);
  return value;
}

std::string Base64(const std::string& bytes) {
  static constexpr char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  uint32_t bits = 0;
  int held = 0;
  for (char const c : bytes) {
    bits = (bits << 8U) | static_cast<uint8_t>(c);
    for (held += 8; held >= 6; held -= 6)
      out += k[(bits >> static_cast<uint32_t>(held - 6)) & 63U];
  }
  if (held > 0) out += k[(bits << static_cast<uint32_t>(6 - held)) & 63U];
  out.append((4 - out.size() % 4) % 4, '=');
  return out;
}

std::string FromBase64(const std::string& text) {
  std::string out;
  uint32_t bits = 0;
  int held = 0;
  for (char const c : text) {
    int value = -1;
    if (c >= 'A' && c <= 'Z') value = c - 'A';
    if (c >= 'a' && c <= 'z') value = c - 'a' + 26;
    if (c >= '0' && c <= '9') value = c - '0' + 52;
    if (c == '+') value = 62;
    if (c == '/') value = 63;
    if (value < 0) continue;
    bits = (bits << 6U) | static_cast<uint32_t>(value);
    held += 6;
    if (held >= 8) out += static_cast<char>((bits >> static_cast<uint32_t>(held -= 8)) & 0xFFU);
  }
  return out;
}

XmlNode SongRef(TrackId id) {
  return {.name = "Song", .attributes = {{"id", std::to_string(id)}}, .text = {}, .children = {}};
}

XmlNode ToTree(const Backup& b) {
  XmlNode root{.name = kRoot, .attributes = {{"version", "1"}}, .text = {}, .children = {}};
  XmlNode& settings = Child(root, "Settings");
  for (auto const& [name, value] : b.settings)
    Child(settings, name, value);
  XmlNode& folders = Child(root, "MusicFolders");
  for (auto const& f : b.folders)
    Child(folders, "Folder", f);
  XmlNode& presets = Child(root, "EqualizerPresets");
  for (auto const& p : b.eqPresets) {
    std::string gains;
    for (float const g : p.gains)
      gains += (gains.empty() ? "" : " ") + std::to_string(g);
    Child(presets, "Preset", gains).attributes = {{"name", p.name}};
  }
  XmlNode& songs = Child(root, "Songs");
  for (auto const& [id, info] : b.songs)
    Child(songs, "Song").attributes = {{"id", std::to_string(id)},
                                       {"file", info.path},
                                       {"seconds", std::to_string(info.seconds)},
                                       {"audioHash", info.hash}};
  XmlNode& favourites = Child(root, "Favourites");
  for (TrackId const id : b.favourites)
    favourites.children.push_back(SongRef(id));
  XmlNode& playlists = Child(root, "Playlists");
  for (auto const& p : b.playlists) {
    XmlNode& list = Child(playlists, "Playlist");
    list.attributes = {{"name", p.name}, {"coverSong", std::to_string(p.coverTrack)}};
    for (TrackId const id : p.tracks)
      list.children.push_back(SongRef(id));
    if (!p.picture.empty()) Child(list, "Picture", Base64(p.picture));
  }
  XmlNode& plays = Child(root, "PlayCounts");
  for (auto const& [id, s] : b.stats)
    Child(plays, "Song").attributes = {{"id", std::to_string(id)},
                                       {"plays", std::to_string(s.count)},
                                       {"lastPlayed", std::to_string(s.last)}};
  XmlNode& recents = Child(root, "RecentFiles");
  for (auto const& r : b.recents)
    Child(recents, "File", r.path).attributes = {{"title", r.title},
                                                 {"opened", std::to_string(r.openedAt)},
                                                 {"bytes", std::to_string(r.sizeBytes)}};
  XmlNode& history = Child(root, "SearchHistory");
  for (auto const& q : b.searchHistory)
    Child(history, "Search", q);
  return root;
}

TrackId Id(const XmlNode& n) {
  return Number<TrackId>(n.attribute("id"));
}

void FromSection(const XmlNode& section, Backup& b) {
  for (auto const& n : section.children) {
    if (section.name == "Settings") {
      b.settings.emplace_back(n.name, n.text);
    } else if (section.name == "MusicFolders") {
      b.folders.push_back(n.text);
    } else if (section.name == "EqualizerPresets") {
      EqUserPreset p;
      p.name = n.attribute("name");
      size_t at = 0;
      for (float& gain : p.gains) {
        size_t const end = n.text.find(' ', at);
        gain = std::clamp(Number<float>(n.text.substr(at, end - at)), -12.f, 12.f);
        if (end == std::string::npos) break;
        at = end + 1;
      }
      if (!p.name.empty()) b.eqPresets.push_back(std::move(p));
    } else if (section.name == "Songs") {
      if (Id(n) != 0)
        b.songs[Id(n)] = {.path = n.attribute("file"),
                          .hash = n.attribute("audioHash"),
                          .seconds = Number<double>(n.attribute("seconds"))};
    } else if (section.name == "Favourites") {
      if (Id(n) != 0) b.favourites.insert(Id(n));
    } else if (section.name == "Playlists") {
      BackupPlaylist p;
      p.name = n.attribute("name");
      p.coverTrack = Number<TrackId>(n.attribute("coverSong"));
      for (auto const& child : n.children) {
        if (child.name == "Song" && Id(child) != 0) p.tracks.push_back(Id(child));
        if (child.name == "Picture") p.picture = FromBase64(child.text);
      }
      b.playlists.push_back(std::move(p));
    } else if (section.name == "PlayCounts") {
      if (Id(n) != 0)
        b.stats[Id(n)] = {.count = Number<int>(n.attribute("plays")),
                          .last = Number<int64_t>(n.attribute("lastPlayed"))};
    } else if (section.name == "RecentFiles") {
      if (!n.text.empty())
        b.recents.push_back({.path = n.text,
                             .title = n.attribute("title"),
                             .openedAt = Number<int64_t>(n.attribute("opened")),
                             .sizeBytes = Number<uint64_t>(n.attribute("bytes"))});
    } else if (section.name == "SearchHistory") {
      b.searchHistory.push_back(n.text);
    }
  }
}

}  // namespace

bool WriteBackupFile(const std::filesystem::path& file, const Backup& backup, std::string& error) {
  return WriteXmlFile(file, ToTree(backup), error);
}

bool ReadBackupFile(const std::filesystem::path& file, Backup& backup, std::string& error) {
  XmlNode root;
  if (!ReadXmlFile(file, root, error)) return false;
  if (root.name != kRoot || root.attribute("version") != "1") {
    error = "not a Vaporwave backup";
    return false;
  }
  backup = {};
  for (auto const& section : root.children)
    FromSection(section, backup);
  if (backup.settings.empty()) {
    error = "the backup holds no settings";
    return false;
  }
  return true;
}

}  // namespace vw
