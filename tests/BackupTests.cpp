// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "library/AudioHash.h"
#include "library/Backup.h"
#include "util/Text.h"

#include <algorithm>
#include <map>
#include <string>

namespace vw::tests {
namespace {

// Every setting moved away from its default. A new setting that is not added to the backup table
// is not caught here, but a table entry that does not read back is.
Settings Changed() {
  Settings s;
  s.appearance = 2;
  s.colorKind[0] = 1;
  s.colorKind[1] = 2;
  for (int m = 0; m < 2; ++m)
    for (int i = 0; i < 3; ++i)
      s.customRgb[m][i] = static_cast<float>(10 + m * 3 + i) / 255.f;
  s.artColors = false;
  s.barArtColors = true;
  s.skipSplash = true;
  s.language = "de";
  s.artworkCacheMiB = 512;
  s.volume = 0.25f;
  s.speed = 1.25f;
  s.pitch = 0.75f;
  s.linkSpeedPitch = false;
  s.shuffle = true;
  s.repeatMode = 2;
  for (size_t i = 0; i < s.tempoPresets.size(); ++i)
    s.tempoPresets[i] = {.speed = 0.6f + 0.1f * static_cast<float>(i), .pitch = 0.7f};
  s.eqEnabled = true;
  for (size_t i = 0; i < s.eqGains.size(); ++i)
    s.eqGains[i] = static_cast<float>(i) - 4.5f;
  s.fxVisualizerExpanded = true;
  s.visualizerGradients = false;
  s.visualizer.enabled = true;
  s.visualizer.edited = true;
  s.visualizer.selected = VisualizerProfile::Alternative;
  s.visualizer.hasPrevious = true;
  for (auto* set : {&s.visualizer.profiles, &s.visualizer.previous})
    for (auto& preset : *set) {
      preset.bars = 2;
      std::ranges::fill(preset.views, decltype(preset.views)::value_type{.height = 120,
                                                                         .variation = 2,
                                                                         .rise = 40,
                                                                         .fall = 90,
                                                                         .flutter = 5,
                                                                         .fullness = 6,
                                                                         .blend = 7,
                                                                         .width = 3});
    }
  for (size_t a = 0; a < kShortcutActions; ++a)
    s.shortcuts[a] = {{.key = static_cast<uint32_t>('A' + a), .ctrl = true, .shift = true}};
  for (size_t c = 0; c < kPadCommands; ++c)
    s.padBindings[c] = static_cast<uint8_t>((s.padBindings[c] + 1) % kPadButtons);
  return s;
}

void EverySettingSurvives() {
  auto const usual = CaptureSettings(Settings{});
  auto const changed = CaptureSettings(Changed());
  Check(usual.size() == changed.size() && usual.size() > 50, "the whole table is captured");
  for (size_t i = 0; i < usual.size(); ++i)
    Check(usual[i].second != changed[i].second, "not changed by the test: " + usual[i].first);
  Settings restored;
  for (auto const& [name, value] : changed)
    ApplySetting(restored, name, value);
  auto const again = CaptureSettings(restored);
  for (size_t i = 0; i < again.size(); ++i)
    Check(again[i].second == changed[i].second, "did not read back: " + again[i].first);
  for (auto const& [name, value] : usual)
    ApplySetting(restored, name, "nonsense");
  Check(CaptureSettings(restored) == again, "unreadable values change nothing");
}

void FillSample(Backup& b) {
  b.settings = CaptureSettings(Changed());
  b.folders = {"C:\\Music", R"(\\nas\songs & more <1>)"};
  b.eqPresets = {{.name = "Mine \"best\"", .gains = {1, -2, 3, 0, 0, 0, 0, 0, 0, 12}}};
  b.songs[11] = {.path = "C:\\Music\\ünï.mp3", .hash = "abc123", .seconds = 215.5};
  b.songs[22] = {.path = "C:\\Music\\b.flac", .hash = "", .seconds = 90};
  b.favourites = {11, 22};
  b.playlists = {{.name = "Road", .tracks = {22, 11}, .coverTrack = 11, .picture = {}},
                 {.name = "Art",
                  .tracks = {},
                  .coverTrack = 0,
                  .picture = std::string("\x89PNG\0\x01\x02", 7)}};
  b.stats[11] = {.count = 7, .last = 1700000000};
  b.recents = {{.path = "D:\\x.wav", .title = "x", .openedAt = 5, .sizeBytes = 99}};
  b.searchHistory = {"night", "  spaced  "};
}

void FileRoundTrip() {
  auto const file = TestPath("backup.xml");
  Backup in;
  FillSample(in);
  std::string error;
  Check(WriteBackupFile(file, in, error), "written: " + error);
  std::string const text = ReadText(file);
  Check(text.find("<Volume>25</Volume>") != std::string::npos, "settings read as plain words");
  Backup out;
  Check(ReadBackupFile(file, out, error), "read: " + error);
  Check(out.settings == in.settings && out.folders == in.folders, "settings and folders");
  Check(out.eqPresets.size() == 1 && out.eqPresets[0].name == in.eqPresets[0].name &&
            out.eqPresets[0].gains == in.eqPresets[0].gains,
        "equaliser presets");
  Check(out.songs.size() == 2 && out.songs.at(11).path == in.songs.at(11).path &&
            out.songs.at(11).hash == "abc123",
        "songs");
  Near(out.songs.at(11).seconds, 215.5, 0.001);
  Check(out.favourites == in.favourites && out.playlists.size() == 2 &&
            out.playlists[0].tracks == in.playlists[0].tracks &&
            out.playlists[0].coverTrack == 11 &&
            out.playlists[1].picture == in.playlists[1].picture,
        "favourites and playlists");
  Check(out.stats.at(11).count == 7 && out.recents.size() == 1 && out.recents[0].sizeBytes == 99 &&
            out.searchHistory == in.searchHistory,
        "history");
}

void DamagedFilesAreRefused() {
  auto const file = TestPath("damaged.xml");
  std::string error;
  Backup out;
  for (std::string const& bad :
       {std::string(), std::string("not xml"), std::string("<Other version=\"1\"/>"),
        std::string("<VaporwaveBackup version=\"1\"><Settings><Volume>1</Volume>"),
        std::string(R"(<!DOCTYPE x [<!ENTITY a "b">]><VaporwaveBackup version="1"/>)"),
        std::string("<VaporwaveBackup version=\"1\"/>")}) {
    WriteText(file, bad);
    Check(!ReadBackupFile(file, out, error) && !error.empty(), "refused: " + bad);
  }
}

void MergeRules() {
  Backup mine, theirs;
  Settings a, b;
  a.volume = 0.6f;
  b.volume = 0.3f;   // both changed, differently
  b.shuffle = true;  // only theirs
  a.speed = 1.5f;    // only mine
  a.pitch = b.pitch = 1.2f;
  mine.settings = CaptureSettings(a);
  theirs.settings = CaptureSettings(b);
  mine.playlists = {{.name = "Road", .tracks = {1, 2}, .coverTrack = 0, .picture = {}}};
  theirs.playlists = {{.name = "road", .tracks = {2, 3}, .coverTrack = 0, .picture = {}},
                      {.name = "New", .tracks = {4}, .coverTrack = 0, .picture = {}}};
  mine.stats[1] = {.count = 5, .last = 10};
  theirs.stats[1] = {.count = 3, .last = 20};
  auto conflicts = FindConflicts(mine, theirs);
  Check(conflicts.size() == 1 && conflicts[0].name == "Volume", "only the real clash is asked");
  auto const merged = [&] {
    Settings s;
    Backup m;
    MergeBackups(mine, theirs, conflicts, m);
    for (auto const& [name, value] : m.settings)
      ApplySetting(s, name, value);
    return std::pair(s, m);
  };
  auto [kept, both] = merged();
  Near(kept.volume, 0.6, 0.001);
  Near(kept.speed, 1.5, 0.001);
  Check(kept.shuffle, "a changed setting beats the default");
  conflicts[0].takeTheirs = true;
  Near(merged().first.volume, 0.3, 0.001);
  Check(both.playlists.size() == 2 && both.playlists[0].tracks == std::vector<TrackId>{1, 2, 3},
        "same-named playlists join");
  Check(both.stats.at(1).count == 5 && both.stats.at(1).last == 20, "the larger figures win");
}

void SongsAreFoundByTheirAudio() {
  auto const wav = [](const char* extra, const char* data) {
    auto const chunk = [](const char* id, const std::string& body) {
      std::string out = id;
      auto const size = static_cast<uint32_t>(body.size());
      for (int i = 0; i < 4; ++i)
        out += static_cast<char>((size >> static_cast<uint32_t>(8 * i)) & 0xFFU);
      return out + body + std::string(size & 1U, '\0');
    };
    return chunk("RIFF", "WAVE" + chunk("LIST", extra) + chunk("data", data));
  };
  auto const first = TestPath("one.wav"), renamed = TestPath("two.wav"), other = TestPath("x.wav");
  WriteText(first, wav("title A", "the very same audio"));
  WriteText(renamed, wav("a different, longer title", "the very same audio"));
  WriteText(other, wav("title A", "something else entirely"));
  std::string const hash = AudioFingerprint(first);
  Check(hash.size() == 64 && hash == AudioFingerprint(renamed), "tags do not matter");
  Check(hash != AudioFingerprint(other), "audio does");

  LibrarySnapshot library;
  Track here;
  here.id = 500;
  here.path = Narrow(renamed.wstring());
  here.durationSec = 100;
  library.tracks.push_back(here);
  Backup b;
  b.songs[7] = {.path = "E:\\old place\\gone.wav", .hash = hash, .seconds = 100};
  b.songs[8] = {.path = "E:\\nowhere.wav", .hash = "00", .seconds = 3};
  b.favourites = {7, 8};
  b.playlists = {{.name = "p", .tracks = {7, 8}, .coverTrack = 7, .picture = {}}};
  b.stats[7] = {.count = 2, .last = 1};
  Check(ResolveSongs(b, library) == 1, "one song is not here");
  Check(b.favourites == std::set<TrackId>{8, 500} && b.playlists[0].coverTrack == 500 &&
            b.playlists[0].tracks == std::vector<TrackId>{500, 8} && b.stats.contains(500),
        "every reference follows the found song");
}

void CaptureAndApply() {
  UserData from;
  from.settings = Changed();
  from.settings.folders = {"C:\\Music"};
  from.favourites = {1};
  uint64_t const id = from.createPlaylist("Keep");
  auto const art = TestPath("art.png");
  WriteText(art, "picture bytes");
  from.findPlaylist(id)->customArt = Narrow(art.wstring());
  Backup b;
  CaptureBackup(from, {}, b);
  UserData to;
  to.settings.lastTrackId = 42;
  to.createPlaylist("Old");
  ApplyBackup(to, b, TestPath("restored-art"));
  auto const want = CaptureSettings(from.settings), got = CaptureSettings(to.settings);
  for (size_t i = 0; i < want.size(); ++i)
    Check(want[i] == got[i], "not applied: " + want[i].first + " " + got[i].second);
  Check(to.settings.lastTrackId == 42, "this PC keeps its own place in the music");
  Check(to.playlists.size() == 1 && to.playlists[0].name == "Keep" && to.favourites.contains(1),
        "lists replaced");
  Check(ReadText(PathFromUtf8(to.playlists[0].customArt)) == "picture bytes", "picture restored");
}

}  // namespace

std::span<const Case> BackupCases() {
  static const Case cases[] = {{.name = "every-setting", .run = EverySettingSurvives},
                               {.name = "file-round-trip", .run = FileRoundTrip},
                               {.name = "damaged-files", .run = DamagedFilesAreRefused},
                               {.name = "merge-rules", .run = MergeRules},
                               {.name = "songs-by-audio", .run = SongsAreFoundByTheirAudio},
                               {.name = "capture-and-apply", .run = CaptureAndApply}};
  return cases;
}

}  // namespace vw::tests
