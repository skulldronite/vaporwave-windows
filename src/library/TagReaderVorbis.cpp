// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/Genres.h"
#include "library/TagReaderInternal.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <functional>
#include <limits>
#include <map>

namespace vw::tags {

bool ReadFlac(const FileReader& r, Track& t, std::string* lyricsOut) {
  uint64_t pos = 0;
  Id3Tag const id3 = ParseId3Header(r);
  if (id3.ok) pos = id3.end;
  uint8_t magic[4];
  if (!r.read(pos, magic, 4) || std::memcmp(magic, "fLaC", 4) != 0) return false;
  pos += 4;
  bool coverFound = false;
  int coverType = -1;
  for (;;) {
    uint8_t h[4];
    if (!r.read(pos, h, 4)) return false;
    bool const last = (h[0] & 0x80u) != 0;
    const auto type = h[0] & 0x7Fu;
    uint32_t const len = be24(h + 1);
    uint64_t const dataOff = pos + 4;
    if (dataOff + len > r.size) return false;
    if (type == 0 && len == 34) {
      uint8_t s[18];
      if (r.read(dataOff, s, 18)) {
        const uint8_t* b = s + 10;
        t.sampleRate = static_cast<int>((uint32_t{b[0]} << 12u) | (uint32_t{b[1]} << 4u) |
                                        (uint32_t{b[2]} >> 4u));
        t.channels = static_cast<int>(((uint32_t{b[2]} >> 1u) & 7u) + 1u);
        t.bitDepth = static_cast<int>((((b[2] & 1u) << 4u) | (uint32_t{b[3]} >> 4u)) + 1);
        uint64_t const total =
            (static_cast<uint64_t>(b[3] & 0xFu) << 32u) | (static_cast<uint64_t>(b[4]) << 24u) |
            (static_cast<uint64_t>(b[5]) << 16u) | (static_cast<uint64_t>(b[6]) << 8u) | b[7];
        if (t.sampleRate > 0 && total > 0)
          t.durationSec = static_cast<double>(total) / t.sampleRate;
      }
    } else if (type == 4 && len > 8 && len < 8u * 1024 * 1024) {
      std::vector<uint8_t> d = r.bytes(dataOff, len);
      Comments c;
      if (ParseVorbisComments(d.data(), d.size(), c)) {
        ApplyComments(c, t);
        if (lyricsOut != nullptr) {
          std::string ly = CommentFirst(c, "LYRICS");
          if (Trim(ly).empty()) ly = CommentFirst(c, "UNSYNCEDLYRICS");
          *lyricsOut = Trim(ly);
        }
      }
    } else if (type == 6 && len > 32) {
      std::vector<uint8_t> d = r.bytes(dataOff, std::min<uint32_t>(len, 4096));
      if (d.size() > 32) {
        uint32_t const picType = be32(d.data());
        uint32_t const mimeLen = be32(d.data() + 4);
        size_t p = 8 + static_cast<size_t>(mimeLen);
        if (p + 4 <= d.size()) {
          uint32_t const descLen = be32(d.data() + p);
          p += 4 + static_cast<size_t>(descLen) + 16;
          if (p + 4 <= d.size()) {
            uint32_t const dataLen = be32(d.data() + p);
            p += 4;
            if (p + dataLen <= len && dataLen > 0) {
              bool const better = !coverFound || (picType == 3 && coverType != 3);
              if (better) {
                t.cover.offset = dataOff + p;
                t.cover.size = dataLen;
                coverFound = true;
                coverType = static_cast<int>(picType);
              }
            }
          }
        }
      }
    }
    pos = dataOff + len;
    if (last) break;
  }
  if (t.durationSec > 0) {  // the picture is not audio: leave it out, as the MP4 reader does
    uint64_t const picture = coverFound ? t.cover.size : 0;
    t.bitrateKbps = BitrateKbps(r.size > picture ? r.size - picture : r.size, t.durationSec);
  }
  return t.sampleRate > 0;
}

bool ReadOgg(const FileReader& r, Track& t, std::string* lyricsOut) {
  uint64_t pos = 0;
  std::vector<uint8_t> packet;
  std::vector<std::vector<uint8_t>> packets;
  constexpr size_t kMaxPacket = size_t{8} * 1024 * 1024;
  // A comment packet with big embedded art can be larger than kMaxPacket: it is skipped (its tags
  // are lost) instead of making the whole file unreadable, so the scan may go on further.
  constexpr uint64_t kMaxHeaderBytes = uint64_t{256} * 1024 * 1024;
  bool oversize = false;
  while (packets.size() < 2 && pos + 27 <= r.size && pos < kMaxHeaderBytes) {
    uint8_t h[27];
    if (!r.read(pos, h, 27) || std::memcmp(h, "OggS", 4) != 0 || h[4] != 0) return false;
    int const nseg = h[26];
    uint8_t segs[255];
    if (!r.read(pos + 27, segs, nseg)) break;
    uint64_t body = pos + 27 + nseg;
    for (int i = 0; i < nseg; ++i) {
      size_t const n = segs[i];
      if (body + n > r.size) return false;
      if (!oversize && packet.size() + n > kMaxPacket) {
        oversize = true;
        packet.clear();
      }
      if (!oversize) {
        std::vector<uint8_t> seg = r.bytes(body, n);
        if (seg.size() != n) return false;
        packet.insert(packet.end(), seg.begin(), seg.end());
      }
      body += n;
      if (n < 255) {
        packets.push_back(std::move(packet));  // an oversize packet is stored empty
        packet.clear();
        oversize = false;
        if (packets.size() >= 2) break;
      }
    }
    pos = body;
  }
  if (packets.size() < 2) return false;
  const auto& id = packets[0];
  if (id.size() >= 8 && std::memcmp(id.data(), "OpusHead", 8) == 0)
    return false;  // Opus: not playable yet
  if (id.size() < 30 || id[0] != 1 || std::memcmp(&id[1], "vorbis", 6) != 0) return false;
  t.channels = id[11];
  const uint32_t sampleRate = le32(&id[12]);
  if (sampleRate == 0 || sampleRate > static_cast<uint32_t>(std::numeric_limits<int>::max()) ||
      t.channels == 0)
    return false;
  t.sampleRate = static_cast<int>(sampleRate);
  t.bitDepth = 16;
  const auto& cm = packets[1];
  if (cm.size() > 7 && cm[0] == 3 && std::memcmp(&cm[1], "vorbis", 6) == 0) {
    Comments c;
    if (ParseVorbisComments(cm.data() + 7, cm.size() - 7, c)) {
      ApplyComments(c, t);
      if (lyricsOut != nullptr) {
        *lyricsOut = Trim(CommentFirst(c, "LYRICS"));
        if (lyricsOut->empty()) *lyricsOut = Trim(CommentFirst(c, "UNSYNCEDLYRICS"));
      }
    }
  }
  // Duration: granule position of the last page.
  size_t const tail = static_cast<size_t>(std::min<uint64_t>(r.size, size_t{64} * 1024));
  std::vector<uint8_t> d = r.bytes(r.size - tail, tail);
  for (size_t i = d.size(); i >= 14; --i) {
    size_t const k = i - 14;
    if (std::memcmp(&d[k], "OggS", 4) == 0) {
      uint64_t const gp = (static_cast<uint64_t>(le32(&d[k + 10])) << 32u) | le32(&d[k + 6]);
      if (gp != ~0ull && t.sampleRate > 0) t.durationSec = static_cast<double>(gp) / t.sampleRate;
      break;
    }
    if (k == 0) break;
  }
  if (t.durationSec > 0) t.bitrateKbps = BitrateKbps(r.size, t.durationSec);
  return t.sampleRate > 0;
}

}  // namespace vw::tags
