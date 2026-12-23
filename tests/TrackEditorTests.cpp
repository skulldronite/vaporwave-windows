// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "library/TagReader.h"
#include "library/TrackEditor.h"

#include <windows.h>

#include <array>
#include <fstream>

namespace vw::tests {
namespace {
std::filesystem::path Fixture(const char* name, const char* destination) {
  auto out = TestPath(destination);
  std::filesystem::copy_file(std::filesystem::path(VW_TAGLIB_FIXTURES) / name, out,
                             std::filesystem::copy_options::overwrite_existing);
  return out;
}
void Save(const EditableTrack& doc, const TrackEdit& edit) {
  auto const prepared = PrepareTrackEdit(doc, edit);
  std::string error;
  Check(prepared->commit(error), error);
}
void FormatsRoundTrip() {
  for (auto const* name : {"lame_cbr.mp3", "sinewave.flac", "has-tags.m4a"}) {
    auto const path = Fixture(name, name);
    auto const original = ReadEditableTrack(path);
    TrackEdit edit;
    edit.fields[0] = "Caf\xc3\xa9 \xe6\x9c\x88";
    edit.fields[1] = "Edited Artist";
    edit.fields[2] = "Edited Album";
    edit.fields[3] = "Album Artist";
    edit.fields[4] = "Rock; Ambient";
    edit.fields[5] = "2026-12-16";
    edit.fields[6] = "3";
    edit.fields[7] = "2";
    Save(original, edit);
    auto changed = ReadEditableTrack(path);
    for (size_t i = 0; i < kEditFieldCount; ++i)
      Check(changed.values[i] == edit.fields[i].value_or(std::string{}),
            "all edited fields round-trip");
    Track track;
    Check(ReadTrackInfo(path, track), "Windows library reads the saved file");
    Check(track.title == changed.values[0] && track.trackNo == 3,
          "library sees edited title and position");
    TrackEdit titleOnly;
    titleOnly.fields[0] = "Second title";
    Save(changed, titleOnly);
    auto again = ReadEditableTrack(path);
    for (size_t i = 1; i < kEditFieldCount; ++i)
      Check(again.values[i] == changed.values[i], "untouched fields preserved");
    TrackEdit clear;
    clear.fields[0] = "";
    clear.fields[6] = "";
    clear.fields[7] = "";
    Save(again, clear);
    auto empty = ReadEditableTrack(path);
    Check(empty.values[0].empty() && empty.values[6].empty() && empty.values[7].empty(),
          "explicit clears remove metadata");
  }
}
void WaveRoundTrip() {
  auto const path = WriteWave("editor.wav");
  auto const doc = ReadEditableTrack(path);
  Check(!doc.artwork, "WAV has restricted controls");
  TrackEdit edit;
  edit.fields[0] = "Wave title";
  edit.fields[1] = "Wave artist";
  edit.fields[2] = "Wave album";
  edit.fields[4] = "Ambient";
  edit.fields[5] = "2026";
  edit.fields[6] = "4";
  Save(doc, edit);
  auto saved = ReadEditableTrack(path);
  Check(saved.values[0] == "Wave title", "WAV metadata round-trip");
  Track track;
  Check(ReadTrackInfo(path, track) && track.title == "Wave title" && track.trackNo == 4,
        "library sees WAV metadata");
  TrackEdit clear;
  clear.fields[6] = "";
  Save(saved, clear);
  Check(ReadTrackInfo(path, track) && track.trackNo == 0,
        "cleared WAV position is absent from library");
  TrackEdit unsupported;
  unsupported.fields[3] = "Album artist";
  bool rejected = false;
  try {
    PrepareTrackEdit(saved, unsupported);
  } catch (...) {
    rejected = true;
  }
  Check(rejected, "WAV unsupported field cannot silently succeed");
}
void Artwork() {
  // Valid one-pixel PNG. TagLib embeds the bytes; the renderer handles decoding.
  std::vector<uint8_t> const png{137, 80, 78, 71,  13,  10, 26, 10, 0,   0,  0,   13,  73, 72,
                                 68,  82, 0,  0,   0,   1,  0,  0,  0,   1,  8,   6,   0,  0,
                                 0,   31, 21, 196, 137, 0,  0,  0,  11,  73, 68,  65,  84, 120,
                                 156, 99, 96, 0,   2,   0,  0,  5,  0,   1,  165, 246, 69, 64,
                                 0,   0,  0,  0,   73,  69, 78, 68, 174, 66, 96,  130};
  for (auto const* name : {"lame_cbr.mp3", "sinewave.flac", "has-tags.m4a"}) {
    auto const path = Fixture(name, (std::string("art-") + name).c_str());
    auto const original = ReadEditableTrack(path);
    TrackEdit edit;
    edit.picture = png;
    Save(original, edit);
    Track track;
    Check(ReadTrackInfo(path, track) && ReadCoverBytes(track) == png,
          "replacement artwork is embedded and visible to library");
    TrackEdit title;
    title.fields[0] = "Art remains";
    Save(ReadEditableTrack(path), title);
    Check(ReadTrackInfo(path, track) && ReadCoverBytes(track) == png,
          "text edit preserves artwork");
  }
}
void ConflictAndCancel() {
  auto const path = WriteWave("conflict.wav");
  auto const original = ReadEditableTrack(path);
  auto const bytes = ReadText(path);
  TrackEdit edit;
  edit.fields[0] = "Do not commit";
  { auto const unused = PrepareTrackEdit(original, edit); }
  Check(ReadText(path) == bytes, "destroying prepared edit leaves original byte-identical");
  auto const prepared = PrepareTrackEdit(original, edit);
  {
    std::ofstream append(path,
                         static_cast<std::ios::openmode>(static_cast<unsigned>(std::ios::binary) |
                                                         static_cast<unsigned>(std::ios::app)));
    append.put('x');
  }
  auto const external = ReadText(path);
  std::string error;
  Check(!prepared->commit(error) && !error.empty(), "concurrent external modification rejected");
  Check(ReadText(path) == external, "conflict never overwrites newer file");
  bool rejected = false;
  try {
    PrepareTrackEdit(original, edit);
  } catch (...) {
    rejected = true;
  }
  Check(rejected, "stale editor baseline rejected before copying");
}
void LockedAndReadOnly() {
  auto const path = WriteWave("readonly.wav");
  auto const doc = ReadEditableTrack(path);
  TrackEdit edit;
  edit.fields[0] = "New title";
  auto const original = ReadText(path);
  Check(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY) != 0, "make read-only fixture");
  bool rejected = false;
  try {
    PrepareTrackEdit(doc, edit);
  } catch (...) {
    rejected = true;
  }
  SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
  Check(rejected && ReadText(path) == original, "read-only original unchanged");
  auto const prepared = PrepareTrackEdit(doc, edit);
  HANDLE lock = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  Check(lock != INVALID_HANDLE_VALUE, "lock fixture");
  std::string error;
  bool const saved = prepared->commit(error);
  CloseHandle(lock);
  Check(!saved && ReadText(path) == original, "locked original unchanged");
}
void InvalidInputs() {
  std::string error;
  TrackEdit edit;
  Check(!ValidateEdit(edit, error), "no changes rejected");
  for (const auto* text : {"0", "-1", "10000", "1/2", "abc"}) {
    edit.fields[6] = text;
    Check(!ValidateEdit(edit, error), "invalid position rejected");
  }
  edit.fields[6].reset();
  for (const auto* text : {"2026-02-30", "2026-13", "tomorrow", "0000"}) {
    edit.fields[5] = text;
    Check(!ValidateEdit(edit, error), "invalid recording date rejected");
  }
  edit.fields[5] = "2024-02-29";
  Check(ValidateEdit(edit, error), "leap day accepted");
  auto const bad = TestPath("bad.mp3");
  WriteText(bad, "ID3 broken");
  bool rejected = false;
  try {
    PrepareTrackEdit(ReadEditableTrack(bad), edit);
  } catch (...) {
    rejected = true;
  }
  Check(rejected && ReadText(bad) == "ID3 broken", "malformed source cannot be overwritten");
}
}  // namespace
std::span<const Case> TrackEditorCases() {
  static const std::array cases{Case{.name = "formats-round-trip", .run = FormatsRoundTrip},
                                Case{.name = "wav-round-trip", .run = WaveRoundTrip},
                                Case{.name = "artwork", .run = Artwork},
                                Case{.name = "conflict-and-cancel", .run = ConflictAndCancel},
                                Case{.name = "locked-and-readonly", .run = LockedAndReadOnly},
                                Case{.name = "validation", .run = InvalidInputs}};
  return cases;
}
}  // namespace vw::tests
