// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Everything a user can configure or create, as one value that can be written to an XML file, read
// back on another PC, merged and applied.

#include "library/UserData.h"

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace vw {

// How a song is recognised elsewhere. In memory songs are TrackIds; this describes each one.
struct SongInfo {
  std::string path;
  std::string hash;  // of the audio data alone
  double seconds = 0;
};

struct BackupPlaylist {
  std::string name;
  std::vector<TrackId> tracks;
  TrackId coverTrack = 0;
  std::string picture;  // PNG bytes of the user's own picture; empty = none
};

struct Backup {
  std::vector<std::pair<std::string, std::string>> settings;  // name, value as text
  std::vector<std::string> folders;
  std::vector<EqUserPreset> eqPresets;
  std::map<TrackId, SongInfo> songs;
  std::set<TrackId> favourites;
  std::vector<BackupPlaylist> playlists;
  std::map<TrackId, PlayStat> stats;
  std::vector<RecentFile> recents;
  std::vector<std::string> searchHistory;
};

// ---- settings as named text values (SettingFields.cpp)
std::vector<std::pair<std::string, std::string>> CaptureSettings(const Settings& settings);
// Unknown names and unreadable values leave the setting as it is.
void ApplySetting(Settings& settings, const std::string& name, const std::string& value);

// ---- this PC (BackupData.cpp)
// Reads song files to fingerprint them, so call it off the UI thread with a copy of the data.
// `out` must be a fresh Backup: it is filled, never moved, because moving its maps can throw.
void CaptureBackup(const UserData& user, const LibrarySnapshot& library, Backup& out);
// Re-points the songs of a backup from another PC at this library. Returns how many were not found.
size_t ResolveSongs(Backup& backup, const LibrarySnapshot& library);
// Replaces everything in `user` with the backup's content. Playlist pictures go under `artDir`.
void ApplyBackup(UserData& user, const Backup& backup, const std::filesystem::path& artDir);

// ---- merging (BackupMerge.cpp)
struct MergeConflict {
  enum class Kind : uint8_t { Setting, EqPreset, PlaylistPicture };
  Kind kind = Kind::Setting;
  std::string name;  // the setting, preset or playlist
  std::string mine, theirs;
  bool takeTheirs = false;  // the user's answer
};
// Settings both sides changed from the default, in different ways.
std::vector<MergeConflict> FindConflicts(const Backup& mine, const Backup& theirs);
// Both together. A changed setting beats a default; `answers` decides the conflicts.
void MergeBackups(const Backup& mine, const Backup& theirs,
                  const std::vector<MergeConflict>& answers, Backup& out);

// ---- the file (BackupXml.cpp)
// Both return false with a short technical reason in `error`.
bool WriteBackupFile(const std::filesystem::path& file, const Backup& backup, std::string& error);
bool ReadBackupFile(const std::filesystem::path& file, Backup& backup, std::string& error);

}  // namespace vw
