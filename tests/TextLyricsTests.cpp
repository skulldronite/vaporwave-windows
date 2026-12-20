// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "library/Genres.h"
#include "library/Lyrics.h"
#include "util/Text.h"

#include <limits>
#include <string>
#include <vector>

namespace vw::tests {
namespace {

void UnicodeAndInvalidUtf8() {
  const std::string text = "Café 日本 🎵";
  Check(Narrow(Widen(text)) == text, "Unicode survives UTF-8/UTF-16 round trip");
  Check(Lower("ÉCOLE") == "école" && EqualsNoCase("École", "éCOLE"), "Unicode case comparison");
  Check(IsValidUtf8(text.data(), text.size()), "valid Unicode accepted");
  const std::vector<std::string> invalid = {"\x80",         "\xc0\xaf",         "\xe0\x80\xaf",
                                            "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xf0\x9f",
                                            "\xe2\x28\xa1"};
  for (const std::string& bytes : invalid)
    Check(!IsValidUtf8(bytes.data(), bytes.size()), "invalid UTF-8 sequence rejected");
  Check(IsValidUtf8("", 0), "empty UTF-8 accepted");
}

void TextFormattingBoundaries() {
  Check(Trim(" \t a b \r\n") == "a b" && Trim("\t \r\n").empty(),
        "trim whitespace without touching interior");
  Check(Split("a;;b;", ';') == std::vector<std::string>({"a", "", "b", ""}),
        "split preserves empty fields");
  Check(CompareNoCase("Track 2", "Track 10") < 0 && CompareNoCase("ALPHA", "alpha") == 0,
        "natural sorting and case-insensitive equality");
  Check(FormatDuration(-1) == "0:00" && FormatDuration(0) == "0:00",
        "nonpositive durations clamp to zero");
  Check(FormatDuration(59.49) == "0:59" && FormatDuration(59.5) == "1:00",
        "duration rounds across minute");
  Check(FormatDuration(3599.5) == "1:00:00" && FormatTotalDuration(3723) == "1 hr 2 min",
        "hour formatting");
  Check(FormatDuration(std::numeric_limits<double>::quiet_NaN()) == "0:00", "NaN duration handled");
  Check(!FormatDuration(std::numeric_limits<double>::infinity()).empty(),
        "infinite duration saturates safely");
  Check(FormatFileSize(1024) == "1 KB" && FormatFileSize(1048576) == "1.0 MB", "file size units");
  // Existing persisted IDs depend on this hash variant; changing its seed would orphan saved
  // favourites.
  Check(Fnv1a64("") == 1469598103934665603ULL && Fnv1a64("abc") == 16242233503745875709ULL,
        "persisted hash remains compatible with fixed vectors");
}

void GenresAndId3Names() {
  Check(ParseGenres("") == std::vector<std::string>({"Unknown"}) &&
            ParseGenres(" <unknown> ") == std::vector<std::string>({"Unknown"}),
        "unknown genre normalization");
  Check(ParseGenres("Rock; Pop") == std::vector<std::string>({"Rock", "Pop", "Rock; Pop"}),
        "individual and combined genres retained");
  Check(ParseGenres("rock;Rock") == std::vector<std::string>({"rock", "rock; Rock"}),
        "case-insensitive deduplication");
  Check(ParseGenres("R&B/Soul") == std::vector<std::string>({"R&B/Soul"}),
        "slash is part of genre name");
  Check(ParseGenres(std::string("Pop\0Dance", 9)) ==
            std::vector<std::string>({"Pop", "Dance", "Pop; Dance"}),
        "NUL-separated genres handled");
  Check(ResolveId3Genre("17") == "Rock" && ResolveId3Genre("(17)Rock") == "Rock",
        "numeric ID3 genres resolved");
  Check(ResolveId3Genre("(RX)(CR)") == "Remix;Cover" && ResolveId3Genre("999") == "999",
        "special and unknown ID3 genres preserved");
  Check(std::string(Id3v1GenreName(-1)).empty() && std::string(Id3v1GenreName(999)).empty(),
        "invalid genre indices");
}

void LrcOrderingAndOffsets() {
  const auto lines =
      ParseLrc("[ti:Song]\n[00:12.50]Hello\n[00:05.00][01:00.5]Chorus\n[00:20]Verse\n");
  Check(lines.size() == 4 && lines[0].text == "Chorus" && lines[1].text == "Hello" &&
            lines[2].text == "Verse",
        "multiple timestamps expand and sort chronologically");
  Near(lines[0].timeSec, 5, 0.000001);
  Near(lines[3].timeSec, 60.5, 0.000001);
  const auto positive = ParseLrc("[00:01.00]One\n[offset:+500]\n[00:02.00]Two");
  Check(positive.size() == 2, "late offset retains both lines");
  Near(positive[0].timeSec, 1.5, 0.000001);
  const auto negative = ParseLrc("[offset:-2000]\n[00:01]One\n[00:03]Two");
  Check(negative.size() == 2, "negative offset retains lines");
  Near(negative[0].timeSec, 0, 0.000001);
  Near(negative[1].timeSec, 1, 0.000001);
}

void LrcMalformedAndActiveLine() {
  const auto lines = ParseLrc(
      "[bad]ignored\n[00:0]invalid\n[00:01.1234]invalid\n"
      "[00:01.00]<00:01.00>Hel<00:01.50>lo\n[00:01]Second\n[00:05]Last\n");
  Check(lines.size() == 3 && lines[0].text == "Hello" && lines[1].text == "Second",
        "malformed tags skipped; ties stable");
  Lyrics lyrics;
  Check(lyrics.activeIndex(0) == -1, "empty lyrics have no active line");
  lyrics.lines = lines;
  Check(lyrics.activeIndex(0.5) == -1 && lyrics.activeIndex(1) == 1 &&
            lyrics.activeIndex(4.99) == 1 && lyrics.activeIndex(5) == 2 &&
            lyrics.activeIndex(100) == 2,
        "active-line boundaries including equal timestamps");
  Check(ParseLrc("[offset:nan]\n[00:01]Line")[0].timeSec == 1, "nonfinite offset ignored");
}

void LyricsTextEncodings() {
  Check(DecodeTextFile({0xef, 0xbb, 0xbf, 'h', 'i'}) == "hi", "UTF-8 BOM stripped");
  Check(DecodeTextFile({0xff, 0xfe, 'h', 0, 'i', 0}) == "hi", "UTF-16 little-endian decoded");
  Check(DecodeTextFile({0xfe, 0xff, 0, 'h', 0, 'i'}) == "hi", "UTF-16 big-endian decoded");
  Check(DecodeTextFile({'c', 'a', 'f', 0xe9}) == "café", "legacy Windows text decoded");
  Check(DecodeTextFile({}).empty(), "empty text decoded");
}

}  // namespace

std::span<const Case> TextLyricsCases() {
  static const Case cases[] = {
      {.name = "unicode-invalid-utf8", .run = UnicodeAndInvalidUtf8},
      {.name = "formatting-boundaries", .run = TextFormattingBoundaries},
      {.name = "genres-id3-names", .run = GenresAndId3Names},
      {.name = "lrc-order-offset", .run = LrcOrderingAndOffsets},
      {.name = "lrc-malformed-active-line", .run = LrcMalformedAndActiveLine},
      {.name = "lyrics-encodings", .run = LyricsTextEncodings}};
  return cases;
}

}  // namespace vw::tests
