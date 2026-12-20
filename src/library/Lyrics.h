// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "library/Track.h"

#include <string>
#include <vector>

namespace vw {

struct LyricLine {
  double timeSec = 0.0;
  std::string text;
};

struct Lyrics {
  bool has = false;
  bool synced = false;           // true when lines carry timestamps
  std::vector<LyricLine> lines;  // sorted by time (synced only)
  std::string plain;             // unsynced text

  // Index of the line that should be highlighted at `timeSec`, or -1 before the first line.
  [[nodiscard]] int activeIndex(double t) const;
};

// Parses standard .lrc text: "[mm:ss.xx]text", several leading tags per line, [offset:+/-ms], and
// ignores metadata tags ([ti:], [ar:] ...) and enhanced "<mm:ss.xx>" word tags.
std::vector<LyricLine> ParseLrc(const std::string& text);

// Decodes a text file's bytes (UTF-8 with/without BOM, UTF-16, or legacy code page) to UTF-8.
std::string DecodeTextFile(const std::vector<uint8_t>& b);

// Synced lyrics from a sibling .lrc first, otherwise embedded lyrics in the file's own tags.
Lyrics LoadLyrics(const Track& t);

}  // namespace vw
