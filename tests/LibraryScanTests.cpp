// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "json/json.hpp"
#include "library/Library.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>

namespace vw::tests {
namespace {

void Scan(Library& library, const std::filesystem::path& folder, bool full = false) {
  library.setFolders({PathToUtf8(folder)});
  library.rescan(full);
  library.waitForScan();
  Check(!library.scanning(), "scan completes and clears running state");
}

void OverlapModifyRenameAndRemoval() {
  auto const folder = TestPath("scan-overlap");
  auto const nested = folder / "nested";
  std::filesystem::create_directories(nested);
  auto const first = nested / "first.wav";
  WriteBytes(first, MakeWave(1));
  Library library;
  library.setFolders({PathToUtf8(folder), PathToUtf8(nested), PathToUtf8(folder / ".")});
  library.rescan();
  library.waitForScan();
  auto const initial = library.snapshot();
  Check(initial->tracks.size() == 1 && library.scanTotal() == 1,
        "overlapping roots produce one track");
  TrackId const originalId = initial->tracks[0].id;
  int64_t const originalAdded = initial->tracks[0].dateAdded;
  library.rescan();
  library.waitForScan();
  Check(library.snapshot()->version > initial->version,
        "rescan publishes a fresh immutable snapshot");
  Check(initial->tracks.size() == 1 && initial->tracks[0].durationSec == 1,
        "held snapshot stays immutable");
  WriteBytes(first, MakeWave(2));
  Scan(library, folder);
  Near(library.snapshot()->tracks[0].durationSec, 2, 0.0001);
  Check(library.snapshot()->tracks[0].id == originalId &&
            library.snapshot()->tracks[0].dateAdded == originalAdded,
        "modified track keeps identity and date added");
  auto const renamed = nested / "renamed.wav";
  std::filesystem::rename(first, renamed);
  Scan(library, folder);
  Check(library.snapshot()->tracks.size() == 1 && library.snapshot()->find(originalId) == nullptr,
        "rename removes old identity");
  std::filesystem::remove(renamed);
  Scan(library, folder);
  Check(library.snapshot()->tracks.empty(), "deleted files leave the library");
  Check(initial->tracks.size() == 1, "old snapshot survives deletion");
}

void LatestScanRequestWins() {
  auto const firstFolder = TestPath("scan-first");
  auto const lastFolder = TestPath("scan-last");
  std::filesystem::create_directories(firstFolder);
  std::filesystem::create_directories(lastFolder);
  for (int i = 0; i < 60; ++i)
    WriteBytes(firstFolder / (std::to_string(i) + ".wav"), MakeWave(0.01));
  WriteBytes(lastFolder / "last.wav", MakeWave(0.02));
  Library library;
  library.setFolders({PathToUtf8(firstFolder)});
  library.rescan();
  library.setFolders({PathToUtf8(lastFolder)});
  library.rescan(true);
  library.rescan(false);
  library.waitForScan();
  auto const final = library.snapshot();
  Check(!library.scanning() && final->tracks.size() == 1 && final->tracks[0].title == "last",
        "folder change and full rebuild request are not lost while scanning");
  library.rescan();
  library.cancelScan();
  library.waitForScan();
  Check(!library.scanning() && library.snapshot()->tracks.size() == 1,
        "cancel preserves usable snapshot");
  library.setFolders({});
  library.rescan();
  library.waitForScan();
  Check(library.snapshot()->tracks.empty(), "empty folder configuration clears library");
}

void CacheVersionAndMalformedEntries() {
  auto const folder = TestPath("scan-cache");
  std::filesystem::create_directories(folder);
  WriteBytes(folder / "cached.wav", MakeWave());
  Library original;
  Scan(original, folder);
  Library restored;
  restored.loadCache();
  Check(restored.snapshot()->tracks.size() == 1, "persisted cache reloads");
  nlohmann::json cache = nlohmann::json::parse(ReadText(TestPath("library_cache.json")));
  cache["tracks"].push_back(cache["tracks"][0]);
  cache["tracks"].push_back({{"p", 42}});
  WriteText(TestPath("library_cache.json"), cache.dump());
  Library malformed;
  malformed.loadCache();
  Check(malformed.snapshot()->tracks.size() == 1,
        "duplicate and malformed cache entries do not create rows");
  cache["version"] = -1;
  WriteText(TestPath("library_cache.json"), cache.dump());
  Library wrongVersion;
  wrongVersion.loadCache();
  Check(wrongVersion.snapshot()->tracks.empty(), "unknown cache version is ignored");
  WriteText(TestPath("library_cache.json"), "{");
  Library broken;
  broken.loadCache();
  Check(broken.snapshot()->tracks.empty(), "broken cache never publishes partial state");
  Scan(broken, folder, true);
  Check(broken.snapshot()->tracks.size() == 1, "full scan recovers from broken cache");
}

void UnreachableFolderKeepsItsSongs() {
  auto const folder = TestPath("scan-offline");
  auto const away = TestPath("scan-offline-away");
  auto const other = TestPath("scan-online");
  std::filesystem::create_directories(folder);
  std::filesystem::create_directories(other);
  WriteBytes(folder / "kept.wav", MakeWave());
  WriteBytes(other / "other.wav", MakeWave());
  Library library;
  library.setFolders({PathToUtf8(folder), PathToUtf8(other)});
  library.rescan();
  library.waitForScan();
  Check(library.snapshot()->tracks.size() == 2, "both folders scanned");
  std::filesystem::rename(folder, away);  // an offline share looks like this
  std::filesystem::remove(other / "other.wav");
  for (bool const full : {false, true}) {
    library.rescan(full);
    library.waitForScan();
    Check(library.snapshot()->tracks.size() == 1 && library.snapshot()->tracks[0].title == "kept",
          "unreachable folder keeps its songs; a readable one still loses deleted files");
  }
  Library restored;
  restored.loadCache();
  Check(restored.snapshot()->tracks.size() == 1, "the saved cache keeps them too");
  restored.setFolders({PathToUtf8(other)});
  restored.rescan();
  restored.waitForScan();
  Check(restored.snapshot()->tracks.empty(), "removing the folder removes its songs");
  std::filesystem::rename(away, folder);
}

// A share dropping in the middle of a full rescan looks like a file that can no longer be opened.
void FullRescanKeepsWhatItCannotOpen() {
  auto const folder = TestPath("scan-locked");
  std::filesystem::create_directories(folder);
  WriteBytes(folder / "locked.wav", MakeWave());
  Library library;
  library.setFolders({PathToUtf8(folder)});
  library.rescan();
  library.waitForScan();
  Check(library.snapshot()->tracks.size() == 1, "scanned once");
  int64_t const added = library.snapshot()->tracks[0].dateAdded;
  std::this_thread::sleep_for(std::chrono::milliseconds(1100));
  std::filesystem::last_write_time(folder / "locked.wav",
                                   std::filesystem::file_time_type::clock::now());
  {
    HANDLE const lock = CreateFileW((folder / "locked.wav").c_str(), GENERIC_READ, 0, nullptr,
                                    OPEN_EXISTING, 0, nullptr);
    Check(lock != INVALID_HANDLE_VALUE, "file locked");
    library.rescan(true);
    library.waitForScan();
    CloseHandle(lock);
  }
  Check(library.snapshot()->tracks.size() == 1, "a full rescan keeps a song it cannot open");
  library.rescan(true);
  library.waitForScan();
  Check(library.snapshot()->tracks[0].dateAdded == added, "a full rescan keeps the date added");
}

void ScanSkipsOurOwnWorkingCopies() {
  auto const folder = TestPath("scan-working-copies");
  std::filesystem::create_directories(folder);
  WriteBytes(folder / "song.wav", MakeWave());
  for (const char* name : {".vaporwave-edit-1.wav", ".Vaporwave-backup-2.wav",
                           ".vaporwave-export-3.wav"})
    WriteBytes(folder / name, MakeWave());
  Library library;
  library.setFolders({PathToUtf8(folder)});
  library.rescan();
  library.waitForScan();
  Check(library.snapshot()->tracks.size() == 1 && library.snapshot()->tracks[0].title == "song",
        "temporary copies made while editing or exporting are not songs");
}

void ScanSkipsMp3WithoutAudio() {
  auto const folder = TestPath("scan-frameless");
  std::filesystem::create_directories(folder);
  WriteBytes(folder / "good.wav", MakeWave());
  WriteText(folder / "broken.mp3", "not MPEG audio");
  Library library;
  Scan(library, folder, true);
  auto const snap = library.snapshot();
  Check(snap->tracks.size() == 1 && snap->tracks[0].title == "good",
        "an .mp3 with no audio frame is not added to the library");
}

}  // namespace

std::span<const Case> LibraryScanCases() {
  static const Case cases[] = {
      {.name = "overlap-modify-rename-delete", .run = OverlapModifyRenameAndRemoval},
      {.name = "latest-request-cancel", .run = LatestScanRequestWins},
      {.name = "cache-version-malformed", .run = CacheVersionAndMalformedEntries},
      {.name = "unreachable-folder", .run = UnreachableFolderKeepsItsSongs},
      {.name = "full-rescan-locked", .run = FullRescanKeepsWhatItCannotOpen},
      {.name = "scan-skips-working-copies", .run = ScanSkipsOurOwnWorkingCopies},
      {.name = "scan-skips-frameless-mp3", .run = ScanSkipsMp3WithoutAudio}};
  return cases;
}

}  // namespace vw::tests
