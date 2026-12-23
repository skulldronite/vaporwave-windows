// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "json/json.hpp"
#include "library/UserData.h"
#include "util/Text.h"

#include <windows.h>
#include <shlobj.h>

#include <array>
#include <limits>
#include <string>
#include <vector>

namespace vw::tests {
void VisualizerPersistenceChecks();
namespace {

void ResetState(std::string_view text = "{}") {
  WriteText(TestPath("state.json"), text);
  std::filesystem::remove(TestPath("state.json.broken"));
  std::filesystem::remove(TestPath("state.json.tmp"));
}

void SettingsRoundTrip() {
  ResetState();
  UserData original;
  Settings& s = original.settings;
  s.appearance = 2;
  s.colorKind[0] = 1;
  s.colorKind[1] = 2;
  s.customRgb[0][0] = 0.125f;
  s.customRgb[1][2] = 0.75f;
  s.artColors = false;
  s.barArtColors = false;
  s.artworkCacheMiB = 512;
  s.skipSplash = true;
  s.volume = 0.25f;
  s.speed = 0.85f;
  s.pitch = 1.25f;
  s.linkSpeedPitch = false;
  s.tempoPresets[1] = {0.77f, 0.91f};
  s.fxVisualizerExpanded = true;
  s.visualizerGradients = false;
  s.eqEnabled = true;
  s.eqGains = {-12, -8, -4, -2, 0, 2, 4, 6, 8, 12};
  s.eqPresets.push_back(
      EqUserPreset{.name = "Headphones", .gains = {3, 2, 1, 0, 0, 0, 1, 2, 3, 4}});
  s.repeatMode = 2;
  s.shuffle = true;
  s.folders = {"C:\\音楽", "D:\\Music"};
  s.lastTrackId = std::numeric_limits<TrackId>::max() - 1;
  s.lastPositionSec = 123.75;
  s.lastTrackPath = "C:\\音楽\\café.flac";
  original.save();
  Check(!std::filesystem::exists(TestPath("state.json.tmp")),
        "successful save replaces temporary file");
  UserData loaded;
  loaded.load();
  const Settings& actual = loaded.settings;
  Check(!actual.protection().eqHeadroom, "limiter-only EQ is the permanent default");
  Near(actual.tempoPresets[1].speed, 0.77, 1e-5);
  Near(actual.tempoPresets[1].pitch, 0.91, 1e-5);
  Check(actual.fxVisualizerExpanded, "expanded visualizer preference survives restart");
  Check(!actual.visualizerGradients, "visualizer gradient preference survives restart");
  Check(actual.appearance == 2 && actual.colorKind[0] == 1 && actual.colorKind[1] == 2,
        "appearance settings round trip");
  Near(actual.customRgb[0][0], 0.125, 0.000001);
  Near(actual.customRgb[1][2], 0.75, 0.000001);
  Check(!actual.artColors && !actual.barArtColors && actual.skipSplash,
        "player appearance flags round trip");
  Check(actual.artworkCacheMiB == 512, "artwork disk limit survives restart");
  Near(actual.volume, s.volume, 0.000001);
  Near(actual.speed, s.speed, 0.000001);
  Near(actual.pitch, s.pitch, 0.000001);
  Check(!actual.linkSpeedPitch && actual.eqEnabled && actual.eqGains == s.eqGains,
        "effects round trip");
  Check(actual.eqPresets.size() == 1 && actual.eqPresets[0].name == "Headphones" &&
            actual.eqPresets[0].gains == s.eqPresets[0].gains,
        "saved equaliser presets round trip");
  Check(actual.repeatMode == 2 && actual.shuffle && actual.folders == s.folders,
        "playback and folders round trip");
  Check(actual.lastTrackId == s.lastTrackId && actual.lastTrackPath == s.lastTrackPath,
        "session identity round trip");
  Near(actual.lastPositionSec, s.lastPositionSec, 0.000001);
}

void RemovedOpenFilesBinding() {
  ResetState(
      R"({"settings":{"shortcuts":{"openFiles":[{"key":79,"ctrl":true}],"mute":[{"key":88}]}}})");
  UserData user;
  user.load();
  auto const mute = static_cast<size_t>(ShortcutAction::Mute);
  Check(user.settings.shortcuts[mute].size() == 1 && user.settings.shortcuts[mute][0].key == 'X',
        "other custom shortcuts survive removal of Open Files");
  for (size_t action = 0; action < kShortcutActions; ++action)
    Check(std::string_view(ShortcutId(action)) != "openFiles",
          "Open Files is not a mappable action");
  user.save();
  auto const saved = nlohmann::json::parse(ReadText(TestPath("state.json")));
  Check(!saved["settings"]["shortcuts"].contains("openFiles"),
        "legacy Open Files binding is dropped on save");
}

void CollectionsRoundTrip() {
  ResetState();
  UserData original;
  original.favourites = {10, 20, std::numeric_limits<TrackId>::max()};
  original.playlists.push_back(
      {.id = 123, .name = "夜", .tracks = {999, 10, 20, 10}, .coverTrack = 20, .customArt = {}});
  original.stats[10] = {.count = 4, .last = 1700000000};
  original.addRecent("C:\\Music\\song.wav", "Song", 123456);
  original.addSearchHistory("Café");
  original.save();
  UserData loaded;
  loaded.load();
  Check(loaded.favourites == original.favourites,
        "all favourite IDs round trip without precision loss");
  Check(loaded.playlists.size() == 1, "playlist count round trip");
  const Playlist& p = loaded.playlists[0];
  Check(p.id == 123 && p.name == "夜" && p.tracks == original.playlists[0].tracks &&
            p.coverTrack == 20,
        "missing IDs and duplicate playlist occurrences survive persistence");
  Check(loaded.stats.at(10).count == 4 && loaded.stats.at(10).last == 1700000000,
        "play statistics round trip");
  Check(loaded.recents.size() == 1 && loaded.recents[0].path == original.recents[0].path &&
            loaded.recents[0].title == "Song" && loaded.recents[0].sizeBytes == 123456 &&
            loaded.recents[0].openedAt == original.recents[0].openedAt,
        "recent file details round trip");
  Check(loaded.searchHistory == original.searchHistory, "search history round trip");
}

void MissingAndBrokenState() {
  ResetState();
  std::filesystem::remove(TestPath("state.json"));
  UserData missing;
  const Settings defaults;
  missing.load();
  Check(missing.playlists.empty() && missing.settings.volume == defaults.volume,
        "missing file uses defaults");
  Check(missing.settings.tempoPresets == Settings::factoryTempo &&
            !missing.settings.fxVisualizerExpanded,
        "older state gets factory FX defaults");
  ResetState(R"({"settings":{"tempoPresets":[{"speed":9,"pitch":0},{"speed":"bad"},null]}})");
  UserData invalidPresets;
  invalidPresets.load();
  Near(invalidPresets.settings.tempoPresets[0].speed, 2, 1e-5);
  Near(invalidPresets.settings.tempoPresets[0].pitch, 0.5, 1e-5);
  Check(invalidPresets.settings.tempoPresets[1] == Settings::factoryTempo[1] &&
            invalidPresets.settings.tempoPresets[2] == Settings::factoryTempo[2],
        "invalid preset fields retain safe factory values");
  for (const std::string_view invalid : {"{broken", R"({"settings":{"volume":"loud"}})"}) {
    ResetState(invalid);
    UserData broken;
    broken.load();
    Check(!std::filesystem::exists(TestPath("state.json")), "broken state moved aside");
    Check(ReadText(TestPath("state.json.broken")) == invalid, "broken state preserved exactly");
    Check(broken.settings.volume == defaults.volume, "invalid volume does not replace default");
  }
}

void FirstLaunchDefaults() {
  ResetState();
  std::filesystem::remove(TestPath("state.json"));
  UserData fresh;
  fresh.load();
  Check(!fresh.settings.barArtColors && !fresh.settings.skipSplash,
        "fresh defaults disable player-bar artwork colours and allow first intro");
  fresh.save();  // A test-mode launch must not consume onboarding even if it saves on exit.
  UserData firstReal;
  firstReal.load();
  firstReal.initializeFirstLaunch();
  Check(firstReal.playIntro() && firstReal.settings.skipSplash,
        "first real launch plays intro while saving skip for subsequent launches");
  PWSTR music = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Music, KF_FLAG_DONT_VERIFY, nullptr, &music)))
    Check(firstReal.settings.folders == std::vector<std::string>{Narrow(music)},
          "fresh library uses actual Windows Music known folder");
  CoTaskMemFree(music);
  UserData second;
  second.load();
  second.initializeFirstLaunch();
  Check(!second.playIntro(), "second launch skips intro");
  second.settings.skipSplash = false;
  second.settings.folders.clear();
  second.settings.barArtColors = true;
  second.save();
  UserData manual;
  manual.load();
  manual.initializeFirstLaunch();
  Check(manual.playIntro() && manual.settings.folders.empty() && manual.settings.barArtColors,
        "manual intro, artwork colours and deliberately empty library survive later launches");
  ResetState(R"({"settings":{"skipSplash":false,"barArtColors":true,"folders":[]}})");
  UserData legacy;
  legacy.load();
  legacy.initializeFirstLaunch();
  Check(!legacy.settings.skipSplash && legacy.settings.barArtColors &&
            legacy.settings.folders.empty(),
        "existing pre-marker state preserves all deliberate choices");
}

void LegacySettingsMigration() {
  struct Expected {
    int mode;
    int appearance;
    int colorKind;
  };
  const Expected cases[] = {{.mode = 0, .appearance = 2, .colorKind = 1},
                            {.mode = 1, .appearance = 2, .colorKind = 2},
                            {.mode = 2, .appearance = 2, .colorKind = 2},
                            {.mode = 3, .appearance = 1, .colorKind = 0}};
  for (const Expected& e : cases) {
    const nlohmann::json state = {
        {"settings", {{"themeMode", e.mode}, {"customAccent", {0.1, 0.2, 0.3}}}}};
    ResetState(state.dump());
    UserData loaded;
    loaded.load();
    const int mode = e.appearance == 1 ? 0 : 1;
    Check(loaded.settings.appearance == e.appearance &&
              loaded.settings.colorKind[mode] == e.colorKind,
          "legacy theme migrates to appearance and per-mode colour");
  }
  ResetState(R"({"settings":{"appearance":99,"colorKindLight":-5,"colorKindDark":99}})");
  UserData loaded;
  loaded.load();
  Check(loaded.settings.appearance == 2 && loaded.settings.colorKind[0] == 0 &&
            loaded.settings.colorKind[1] == 2,
        "theme enumerations clamp to supported ranges");
}

void FailedSavePreservesPreviousFile() {
  ResetState(R"({"settings":{"volume":0.25}})");
  const std::string previous = ReadText(TestPath("state.json"));
  Check(std::filesystem::create_directory(TestPath("state.json.tmp")),
        "block temporary save with a directory");
  UserData user;
  user.settings.volume = 0.75f;
  user.save();
  Check(ReadText(TestPath("state.json")) == previous, "failed save leaves previous state intact");
  Check(std::filesystem::remove(TestPath("state.json.tmp")), "remove save obstruction");
  user.save();
  UserData loaded;
  loaded.load();
  Near(loaded.settings.volume, 0.75, 0.000001);
}

void SaveSurvivesInvalidText() {
  ResetState();
  UserData user;
  user.addRecent("C:\\song.mp3", "Caf\xe9", 1);
  user.save();
  UserData loaded;
  loaded.load();
  Check(loaded.recents.size() == 1, "one bad byte cannot stop the whole file being saved");
}

// Another program (antivirus, backup) holding the file at launch must not cost the user everything.
void LockedSettingsFileIsNotReplaced() {
  std::string const original = R"({"settings":{"volume":0.25}})";
  ResetState(original);
  UserData user;
  {
    HANDLE const lock = CreateFileW((TestPath("state.json")).c_str(), GENERIC_READ, 0,
                                    nullptr, OPEN_EXISTING, 0, nullptr);
    Check(lock != INVALID_HANDLE_VALUE, "settings file locked");
    user.load();
    CloseHandle(lock);
  }
  user.initializeFirstLaunch();
  user.settings.volume = 0.9f;
  user.save();
  Check(user.saveBlocked() && !user.playIntro(), "a file that could not be read is left alone");
  Check(ReadText(TestPath("state.json")) == original, "nothing was written over it");
}

void EveryDamagedFileIsKept() {
  ResetState("first damage");
  std::filesystem::remove(TestPath("state.json.broken"));
  std::filesystem::remove(TestPath("state.json.broken.2"));
  UserData first;
  first.load();
  WriteText(TestPath("state.json"), "second damage");
  UserData second;
  second.load();
  Check(ReadText(TestPath("state.json.broken")) == "first damage" &&
            ReadText(TestPath("state.json.broken.2")) == "second damage",
        "a later damaged file does not overwrite an earlier copy");
}

void PlaylistEditsAndDuplicateOccurrences() {
  UserData user;
  const uint64_t id = user.createPlaylist("  Road trip  ");
  Check(user.playlistNameTaken(" ROAD TRIP "),
        "playlist names compare without case or outer spaces");
  Check(user.findPlaylist(id) != nullptr && user.findPlaylist(id)->name == "Road trip",
        "creation trims name");
  Check(user.addToPlaylist(id, 10), "first addition succeeds");
  Check(!user.addToPlaylist(id, 10), "new additions reject duplicates");
  Check(!user.addToPlaylist(0, 10), "unknown playlist rejects additions");
  user.findPlaylist(id)->tracks = {999, 10, 20, 10, 30};
  user.findPlaylist(id)->coverTrack = 20;
  user.removeFromPlaylist(id, 3);
  Check(user.findPlaylist(id)->tracks == std::vector<TrackId>({999, 10, 20, 30}),
        "remove stored occurrence despite missing earlier song and duplicate IDs");
  user.movePlaylistTrack(id, 1, 3);
  Check(user.findPlaylist(id)->tracks == std::vector<TrackId>({999, 20, 30, 10}),
        "playlist reorder preserves others");
  user.removeFromPlaylist(id, 99);
  user.movePlaylistTrack(id, 99, 0);
  Check(user.findPlaylist(id)->tracks.size() == 4, "out-of-range edits ignored");
  user.removeFromPlaylist(id, 1);
  Check(user.findPlaylist(id)->coverTrack == 0, "removing cover song clears cover selection");
  user.renamePlaylist(id, "   ");
  Check(user.findPlaylist(id)->name == "Road trip", "blank rename ignored");
  user.renamePlaylist(id, "  Night drive  ");
  Check(user.findPlaylist(id)->name == "Night drive", "rename trims spaces");
  user.deletePlaylist(id);
  Check(user.findPlaylist(id) == nullptr, "playlist deleted");
  Check(user.findPlaylist(user.createPlaylist("  "))->name == "New Playlist",
        "blank creation uses default name");
}

void ArtworkLifecycle() {
  UserData user;
  const uint64_t id = user.createPlaylist("Artwork");
  const auto first = TestPath("first.png"), second = TestPath("second.png");
  WriteText(first, "fixture one");
  WriteText(second, "fixture two");
  user.setPlaylistImage(id, PathToUtf8(first));
  user.setPlaylistImage(id, PathToUtf8(first));
  Check(std::filesystem::exists(first), "setting same artwork retains file");
  user.setPlaylistImage(id, PathToUtf8(second));
  Check(!std::filesystem::exists(first) && std::filesystem::exists(second),
        "replacement removes previous artwork");
  user.setPlaylistCover(id, 42);
  Check(!std::filesystem::exists(second) && user.findPlaylist(id)->coverTrack == 42 &&
            user.findPlaylist(id)->customArt.empty(),
        "song cover replaces custom artwork");
  user.clearPlaylistArt(id);
  Check(user.findPlaylist(id)->coverTrack == 0, "clear resets song artwork");
  WriteText(first, "fixture three");
  user.setPlaylistImage(id, PathToUtf8(first));
  user.deletePlaylist(id);
  Check(!std::filesystem::exists(first), "playlist deletion removes custom artwork");
}

void FavouritesHistoryAndRecents() {
  ResetState(R"({"searchHistory":["  Newest ","Middle","NEWEST","Old","Older",""]})");
  UserData migrated;
  migrated.load();
  Check(migrated.searchHistory == std::vector<std::string>({"Newest", "Middle", "Old"}),
        "old history migrates to three newest nonempty unique searches");
  Check(migrated.settings.visualizerGradients, "old settings retain enabled gradients");
  migrated.save();
  UserData restarted;
  restarted.load();
  Check(restarted.searchHistory == migrated.searchHistory, "trimmed history survives restart");
  UserData user;
  user.toggleFavourite(10);
  Check(user.isFavourite(10), "favourite added");
  user.toggleFavourite(10);
  Check(!user.isFavourite(10), "favourite removed");
  user.addSearchHistory("  Queen  ");
  user.addSearchHistory("ABBA");
  user.addSearchHistory("queen");
  user.addSearchHistory("  ");
  Check(user.searchHistory == std::vector<std::string>({"queen", "ABBA"}),
        "history trims, deduplicates and promotes");
  user.removeSearchHistory("queen");
  Check(user.searchHistory == std::vector<std::string>({"ABBA"}), "history removal");
  for (int i = 0; i < 25; ++i) {
    user.addSearchHistory(std::to_string(i));
    user.addRecent(std::to_string(i), "Song", 100);
  }
  Check(user.searchHistory.size() == 3 && user.searchHistory.front() == "24" &&
            user.searchHistory.back() == "22",
        "history capped at three newest queries");
  user.addRecent("10", "Changed", 200);
  Check(user.recents.size() == 20 && user.recents.front().path == "10" &&
            user.recents.front().title == "Changed" && user.recents.front().sizeBytes == 200,
        "recent file promotes and updates without duplication");
  user.removeRecent("10");
  Check(user.recents.size() == 19, "recent removal");
  user.recordPlay(42);
  user.recordPlay(42);
  Check(user.stats.at(42).count == 2 && user.stats.at(42).last > 0,
        "plays increment count and set timestamp");
}

}  // namespace

std::span<const Case> UserDataCases() {
  static const Case cases[] = {
      {.name = "settings-round-trip", .run = SettingsRoundTrip},
      {.name = "removed-open-files-binding", .run = RemovedOpenFilesBinding},
      {.name = "visualizer-preferences", .run = VisualizerPersistenceChecks},
      {.name = "collections-round-trip", .run = CollectionsRoundTrip},
      {.name = "missing-and-broken-state", .run = MissingAndBrokenState},
      {.name = "first-launch-defaults", .run = FirstLaunchDefaults},
      {.name = "legacy-migration", .run = LegacySettingsMigration},
      {.name = "failed-save", .run = FailedSavePreservesPreviousFile},
      {.name = "invalid-text-save", .run = SaveSurvivesInvalidText},
      {.name = "locked-file", .run = LockedSettingsFileIsNotReplaced},
      {.name = "damaged-copies", .run = EveryDamagedFileIsKept},
      {.name = "playlist-edits", .run = PlaylistEditsAndDuplicateOccurrences},
      {.name = "artwork-lifecycle", .run = ArtworkLifecycle},
      {.name = "favourites-history-recents", .run = FavouritesHistoryAndRecents}};
  return cases;
}

}  // namespace vw::tests
