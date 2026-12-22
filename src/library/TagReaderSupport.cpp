// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/Genres.h"
#include "library/TagReaderInternal.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <map>

namespace vw::tags {

uint32_t be32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24u) | (static_cast<uint32_t>(p[1]) << 16u) |
         (static_cast<uint32_t>(p[2]) << 8u) | p[3];
}
uint32_t be24(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 16u) | (static_cast<uint32_t>(p[1]) << 8u) | p[2];
}
uint32_t be16(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 8u) | p[1];
}
uint32_t le32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[3]) << 24u) | (static_cast<uint32_t>(p[2]) << 16u) |
         (static_cast<uint32_t>(p[1]) << 8u) | p[0];
}
uint32_t le16(const uint8_t* p) {
  return (static_cast<uint32_t>(p[1]) << 8u) | p[0];
}
uint32_t synchsafe(const uint8_t* p) {
  return ((p[0] & 0x7Fu) << 21u) | ((p[1] & 0x7Fu) << 14u) | ((p[2] & 0x7Fu) << 7u) |
         (p[3] & 0x7Fu);
}

int LeadingInt(const std::string& s) {
  int v = 0;
  size_t i = 0;
  while (i < s.size() && (s[i] == ' '))
    ++i;
  bool any = false;
  for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) {
    v = v * 10 + (s[i] - '0');
    any = true;
    if (v > 100000) break;
  }
  return any ? v : 0;
}

std::string StripNuls(std::string s) {
  while (!s.empty() && s.back() == '\0')
    s.pop_back();
  return s;
}

std::string JoinNonEmpty(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (const auto& s : v) {
    std::string const t = Trim(s);
    if (t.empty()) continue;
    if (!out.empty()) out += sep;
    out += t;
  }
  return out;
}

bool ParseVorbisComments(const uint8_t* d, size_t n, Comments& out) {
  size_t p = 0;
  if (n < 8) return false;
  uint32_t const vendor = le32(d);
  p = 4 + static_cast<size_t>(vendor);
  if (p + 4 > n) return false;
  uint32_t const count = le32(d + p);
  p += 4;
  for (uint32_t i = 0; i < count; ++i) {
    if (p + 4 > n) break;
    uint32_t const len = le32(d + p);
    p += 4;
    if (len > n - p) break;
    std::string const c(reinterpret_cast<const char*>(d) + p, len);
    p += len;
    size_t const eq = c.find('=');
    if (eq == std::string::npos || eq == 0) continue;
    std::string key = c.substr(0, eq);
    std::ranges::transform(key, key.begin(), [](char ch) {
      return ch >= 'a' && ch <= 'z' ? static_cast<char>(ch - 32) : ch;
    });
    out.emplace_back(key, TagTextToUtf8(c.data() + eq + 1, c.size() - eq - 1));
  }
  return true;
}

std::vector<std::string> CommentAll(const Comments& c, const char* key) {
  std::vector<std::string> v;
  for (const auto& kv : c)
    if (kv.first == key) v.push_back(kv.second);
  return v;
}
std::string CommentFirst(const Comments& c, const char* key) {
  auto const found = std::ranges::find_if(c, [&](const auto& item) { return item.first == key; });
  return found == c.end() ? std::string{} : found->second;
}

void ApplyComments(const Comments& c, Track& t) {
  t.title = Trim(CommentFirst(c, "TITLE"));
  t.artist = JoinNonEmpty(CommentAll(c, "ARTIST"), ", ");
  t.album = Trim(CommentFirst(c, "ALBUM"));
  t.albumArtist = Trim(CommentFirst(c, "ALBUMARTIST"));
  if (t.albumArtist.empty()) t.albumArtist = Trim(CommentFirst(c, "ALBUM ARTIST"));
  t.genreRaw = JoinNonEmpty(CommentAll(c, "GENRE"), ";");
  std::string date = CommentFirst(c, "DATE");
  if (date.empty()) date = CommentFirst(c, "YEAR");
  t.year = LeadingInt(date);
  if (t.year > 0 && t.year < 1000) t.year = 0;
  t.trackNo = LeadingInt(CommentFirst(c, "TRACKNUMBER"));
  std::string disc = CommentFirst(c, "DISCNUMBER");
  if (disc.empty()) disc = CommentFirst(c, "DISC");
  t.discNo = LeadingInt(disc);
  t.hasLyrics =
      !Trim(CommentFirst(c, "LYRICS")).empty() || !Trim(CommentFirst(c, "UNSYNCEDLYRICS")).empty();
}

int BitrateKbps(uint64_t bytes, double seconds) {
  if (!(seconds > 0.0) || !std::isfinite(seconds)) return 0;
  const double value = static_cast<double>(bytes) * 8.0 / seconds / 1000.0;
  if (value >= std::numeric_limits<int>::max()) return std::numeric_limits<int>::max();
  return static_cast<int>(std::lround(value));
}

}  // namespace vw::tags
