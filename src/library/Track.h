// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vw {

using TrackId = uint64_t;

// Where a track's cover art lives: embedded in the audio file (byte range) or a loose image next to
// it.
struct CoverRef {
  uint64_t offset = 0;
  uint32_t size = 0;
  std::string externalPath;  // when set, the image is this file instead
  [[nodiscard]] bool valid() const { return size > 0 || !externalPath.empty(); }
};

struct Track {
  TrackId id = 0;    // stable: hash of the lower-cased path
  std::string path;  // UTF-8
  std::string title;
  std::string artist;  // as tagged (may list several artists)
  std::string albumArtist;
  std::string album;
  std::string genreRaw;
  std::vector<std::string> genres;  // cleaned, never empty ("Unknown" when untagged)
  int year = 0;
  int trackNo = 0;
  int discNo = 0;
  double durationSec = 0.0;
  std::string format = "AUDIO";  // MP3, FLAC, WAV, M4A, OGG, ...
  int sampleRate = 0;
  int bitDepth = 0;
  int channels = 0;
  int bitrateKbps = 0;
  uint64_t sizeBytes = 0;
  int64_t mtime = 0;      // file time, used to know when the cache entry is stale
  int64_t dateAdded = 0;  // unix seconds the library first saw the file
  CoverRef cover;
  std::string folder;       // the library folder it was found in; empty for opened files
  bool hasLyrics = false;   // embedded lyrics present (a sibling .lrc is looked up on demand)
  bool fromLibrary = true;  // false for files opened ad-hoc

  // Derived keys, filled by FinalizeTrack().
  std::string albumKey;       // groups tracks into albums
  std::string primaryArtist;  // first listed artist, used to group artists
  std::string searchBlob;     // lower-cased title/artist/album/format for fast searching
};

// Fills ids/keys/search text after tags were read. Safe to call repeatedly.
void FinalizeTrack(Track& t);

// "FLAC . 24-bit . 96 kHz . Lossless" style string.
std::string TechnicalDetails(const Track& t);

}  // namespace vw
