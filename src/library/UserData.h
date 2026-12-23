// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/AudioProtection.h"
#include "library/Library.h"
#include "library/PadBindings.h"
#include "library/Shortcuts.h"
#include "library/VisualizerSettings.h"

#include <array>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace vw {

struct Playlist {
  uint64_t id = 0;
  std::string name;
  std::vector<TrackId> tracks;
  TrackId coverTrack = 0;  // a song whose cover the user picked; 0 = none
  std::string customArt;   // A cropped PNG path. Overrides the song cover; empty means none.
};

struct PlayStat {
  int count = 0;
  int64_t last = 0;  // unix seconds
};

struct RecentFile {
  std::string path;
  std::string title;
  int64_t openedAt = 0;
  uint64_t sizeBytes = 0;
};

// a saved equaliser setting of the user's own ("My presets")
struct EqUserPreset {
  std::string name;
  std::array<float, 10> gains{};
};

struct Settings {
  int appearance = 0;         // 0 System (follows Windows), 1 Light, 2 Dark
  int colorKind[2] = {0, 0};  // per mode [0 light, 1 dark]: 0 default colours, 1 Vaporwave (the
                              // neon pink one), 2 custom
  float customRgb[2][3] = {{0.298f, 0.490f, 0.851f},
                           {0.298f, 0.490f, 0.851f}};  // the custom colour for each mode
  bool artColors = true;      // Now Playing takes its accent from the cover art
  bool barArtColors = false;  // opt in to artwork colours on the player bar
  ShortcutMap shortcuts = DefaultShortcuts();
  PadBindings padBindings = DefaultPadBindings();  // controller button for each command
  bool skipSplash = false;
  std::string language = "en";   // the interface language (a code from vw::Languages())
  uint64_t artworkCacheMiB = 0;  // 0 = unlimited disk artwork; RAM remains bounded
  float volume = 0.85f;
  float speed = 1.0f;
  float pitch = 1.0f;
  bool linkSpeedPitch = true;
  struct TempoPreset {
    float speed = 1, pitch = 1;
    bool operator==(const TempoPreset&) const = default;
  };
  static constexpr std::array<TempoPreset, 4> factoryTempo{{{.speed = 0.85f, .pitch = 0.85f},
                                                            {.speed = 0.90f, .pitch = 0.95f},
                                                            {.speed = 1.20f, .pitch = 1.05f},
                                                            {.speed = 1.25f, .pitch = 1.25f}}};
  std::array<TempoPreset, 4> tempoPresets = factoryTempo;
  [[nodiscard]] static ProtectionSettings protection() { return {}; }
  bool fxVisualizerExpanded = false;
  bool visualizerGradients = true;
  VisualizerPreferences visualizer;
  bool eqEnabled = false;
  std::array<float, 10> eqGains{};
  std::vector<EqUserPreset> eqPresets;
  int repeatMode = 1;  // 0 off, 1 all, 2 one
  bool shuffle = false;
  std::vector<std::string> folders;
  TrackId lastTrackId = 0;
  double lastPositionSec = 0.0;
  std::string lastTrackPath;  // for tracks opened outside the library
};

// Everything the user creates. UI thread only. Saved atomically a moment after the last change.
class UserData {
 public:
  Settings settings;
  std::set<TrackId> favourites;
  std::vector<Playlist> playlists;
  std::unordered_map<TrackId, PlayStat> stats;
  std::vector<RecentFile> recents;
  std::vector<std::string> searchHistory;

  void load();
  void save();
  // Only a real app launch consumes onboarding; test launches may load/save without doing so.
  void initializeFirstLaunch();
  [[nodiscard]] bool playIntro() const { return m_firstLaunchIntro || !settings.skipSplash; }
  // True when an existing settings file could not be opened: this session then writes nothing, so
  // the file is still whole at the next launch.
  [[nodiscard]] bool saveBlocked() const { return m_saveBlocked; }
  void markDirty() {
    m_dirty = true;
    m_dirtySince = nowMs();
  }
  // Call every frame; writes the file ~1.5 s after the last change.
  void flushIfDue();

  [[nodiscard]] bool isFavourite(TrackId id) const { return favourites.contains(id); }
  void toggleFavourite(TrackId id);

  uint64_t createPlaylist(const std::string& name);
  Playlist* findPlaylist(uint64_t id);
  void deletePlaylist(uint64_t id);
  void renamePlaylist(uint64_t id, const std::string& name);
  void setPlaylistImage(uint64_t id, const std::string& pngPath);  // the user's own picture
  void setPlaylistCover(uint64_t id, TrackId track);               // a song's cover
  void clearPlaylistArt(uint64_t id);                              // back to the first song's cover
  bool addToPlaylist(uint64_t id, TrackId track);                  // false when already present
  void removeFromPlaylist(uint64_t id, size_t position);
  void movePlaylistTrack(uint64_t id, size_t from, size_t to);
  [[nodiscard]] bool playlistNameTaken(const std::string& name) const;

  void recordPlay(TrackId id);
  void addRecent(const std::string& path, const std::string& title, uint64_t sizeBytes);
  void removeRecent(const std::string& path);

  void addSearchHistory(const std::string& query);
  void removeSearchHistory(const std::string& query);

 private:
  static int64_t nowMs();
  bool m_dirty = false;
  bool m_saveBlocked = false;
  bool m_startupInitialized = false;
  bool m_firstLaunchIntro = false;
  int64_t m_dirtySince = 0;
};

// "Spotlight" lists, matching the Android app. Each returns indices into snap.tracks.
std::vector<int> RecentlyAddedTracks(const LibrarySnapshot& snap, size_t limit = 200);
std::vector<int> MostPlayedTracks(const LibrarySnapshot& snap, const UserData& u,
                                  size_t limit = 125);  // play count x duration
std::vector<int> RecentlyPlayedTracks(const LibrarySnapshot& snap, const UserData& u,
                                      size_t limit = 125);

}  // namespace vw
