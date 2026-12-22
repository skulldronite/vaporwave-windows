// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "library/TagReader.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <string>

namespace vw::tests {
namespace {

Bytes Comments() {
  Bytes bytes;
  AppendLe32(bytes, 0);
  std::array<std::string_view, 5> const entries = {"TITLE=Night", "ARTIST=Singer", "ALBUM=Record",
                                                   "TRACKNUMBER=7",
                                                   "LYRICS=These are embedded lyrics"};
  AppendLe32(bytes, static_cast<uint32_t>(entries.size()));
  for (auto const entry : entries) {
    AppendLe32(bytes, static_cast<uint32_t>(entry.size()));
    AppendText(bytes, entry);
  }
  return bytes;
}

Bytes FlacMetadata() {
  Bytes bytes;
  AppendText(bytes, "fLaC");
  bytes.insert(bytes.end(), {0, 0, 0, 34});
  Bytes stream(34, 0);
  stream[0] = stream[2] = 0x10;
  uint64_t const packed =
      (uint64_t{48000} << 44u) | (uint64_t{1} << 41u) | (uint64_t{15} << 36u) | uint64_t{96000};
  for (size_t i = 0; i < 8; ++i)
    stream[10 + i] = static_cast<uint8_t>(packed >> ((7 - i) * 8));
  bytes.insert(bytes.end(), stream.begin(), stream.end());
  Bytes const comments = Comments();
  bytes.push_back(0x84);
  auto const size = static_cast<uint32_t>(comments.size());
  bytes.push_back(static_cast<uint8_t>(size >> 16u));
  bytes.push_back(static_cast<uint8_t>(size >> 8u));
  bytes.push_back(static_cast<uint8_t>(size));
  bytes.insert(bytes.end(), comments.begin(), comments.end());
  return bytes;
}

Bytes Box(std::string_view type, const Bytes& payload) {
  Bytes bytes;
  AppendBe32(bytes, static_cast<uint32_t>(payload.size()) + 8);
  AppendText(bytes, type);
  bytes.insert(bytes.end(), payload.begin(), payload.end());
  return bytes;
}

void Append(Bytes& bytes, const Bytes& more) {
  bytes.insert(bytes.end(), more.begin(), more.end());
}

Bytes Mp4Metadata() {
  Bytes entry(28, 0);
  entry[7] = 1;
  entry[17] = 2;
  entry[19] = 16;
  entry[24] = 0xbb;
  entry[25] = 0x80;
  Bytes stsd(8, 0);
  stsd[7] = 1;
  Append(stsd, Box("mp4a", entry));
  Bytes moov = Box("trak", Box("mdia", Box("minf", Box("stbl", Box("stsd", stsd)))));
  Bytes mvhd(20, 0);
  mvhd[14] = 0xbb;
  mvhd[15] = 0x80;
  mvhd[17] = 0x01;
  mvhd[18] = 0x77;
  mvhd[19] = 0x00;
  Append(moov, Box("mvhd", mvhd));
  Bytes data(8, 0);
  data[3] = 1;
  AppendText(data, "Night");
  Bytes meta(4, 0);
  Append(meta, Box("ilst", Box(std::string("\xA9") + "nam", Box("data", data))));
  Append(moov, Box("udta", Box("meta", meta)));
  Bytes file = Box("ftyp", {'M', '4', 'A', ' ', 0, 0, 0, 0});
  Append(file, Box("moov", moov));
  return file;
}

Bytes OggMetadata() {
  Bytes id(30, 0);
  id[0] = 1;
  std::string_view const magic = "vorbis";
  std::ranges::copy(magic, id.begin() + 1);
  id[11] = 2;
  id[12] = 0x80;
  id[13] = 0xbb;
  id[28] = 0xb8;
  id[29] = 1;
  Bytes comment{3};
  AppendText(comment, magic);
  Append(comment, Comments());
  comment.push_back(1);
  Bytes page(27, 0);
  page[0] = 'O';
  page[1] = 'g';
  page[2] = 'g';
  page[3] = 'S';
  page[5] = 2;
  page[26] = 2;
  page.push_back(static_cast<uint8_t>(id.size()));
  page.push_back(static_cast<uint8_t>(comment.size()));
  Append(page, id);
  Append(page, comment);
  return page;
}

void FlacTagsAndTruncation() {
  auto const path = TestPath("metadata.flac");
  Bytes const fixture = FlacMetadata();
  WriteBytes(path, fixture);
  Track track;
  Check(ReadTrackInfo(path, track), "parse FLAC metadata blocks");
  Check(track.title == "Night" && track.artist == "Singer" && track.trackNo == 7,
        "FLAC Vorbis tags");
  Check(track.sampleRate == 48000 && track.channels == 2 && track.bitDepth == 16,
        "FLAC STREAMINFO");
  Near(track.durationSec, 2, 0);
  Check(ReadEmbeddedLyrics(path) == "These are embedded lyrics", "FLAC embedded lyrics");
  for (size_t const length : {size_t{4}, size_t{8}, size_t{25}, fixture.size() - 1}) {
    WriteBytes(path, std::span(fixture).first(length));
    Track truncated;
    Check(!ReadTrackInfo(path, truncated), "truncated FLAC blocks rejected");
  }
}

void Mp4TagsAndMalformedBoxes() {
  auto const path = TestPath("metadata.m4a");
  Bytes fixture = Mp4Metadata();
  WriteBytes(path, fixture);
  Track track;
  Check(ReadTrackInfo(path, track), "parse nested MP4 audio sample entry");
  Check(track.title == "Night" && track.sampleRate == 48000 && track.channels == 2,
        "MP4 text and audio fields");
  Near(track.durationSec, 2, 0);
  for (Bytes const& broken :
       {Bytes{0, 0, 0, 1, 'm', 'o', 'o', 'v', 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff},
        Box("moov", {})}) {
    WriteBytes(path, broken);
    Track invalid;
    Check(!ReadTrackInfo(path, invalid), "overflowing and audio-free MP4 boxes rejected");
  }
  fixture.pop_back();
  WriteBytes(path, fixture);
  Track truncated;
  Check(!ReadTrackInfo(path, truncated), "top-level MP4 truncation rejected");
}

void Mp4WronglyEncodedTitle() {
  auto const path = TestPath("latin.m4a");
  Bytes fixture = Mp4Metadata();
  std::string_view const title = "Night";
  auto const found = std::search(fixture.begin(), fixture.end(), title.begin(), title.end());
  Check(found != fixture.end(), "fixture title located");
  found[1] = 0xe9;
  WriteBytes(path, fixture);
  Track track;
  Check(ReadTrackInfo(path, track) && track.title == "Néght", "MP4 text holding Windows-1252");
}

void OggTagsAndPacketBounds() {
  auto const path = TestPath("metadata.ogg");
  Bytes fixture = OggMetadata();
  WriteBytes(path, fixture);
  Track track;
  Check(ReadTrackInfo(path, track), "parse Ogg Vorbis identification and comments");
  Check(track.title == "Night" && track.sampleRate == 48000 && track.channels == 2,
        "Ogg metadata fields");
  Check(ReadEmbeddedLyrics(path) == "These are embedded lyrics", "Ogg embedded lyrics");
  fixture.pop_back();
  WriteBytes(path, fixture);
  Track truncated;
  Check(!ReadTrackInfo(path, truncated), "truncated lacing segment rejected");
}

void ReusedTrackHasNoStaleMetadata() {
  Track track;
  track.title = "Old title";
  track.artist = "Old artist";
  track.album = "Old album";
  track.cover.externalPath = "C:\\not-a-real-cover.png";
  auto const path = WriteWave("clean-metadata.wav");
  Check(ReadTrackInfo(path, track), "read a new file into reused track output");
  Check(track.title == "clean-metadata" && track.artist == "Unknown Artist" && !track.cover.valid(),
        "old tags and artwork cannot leak into the new file");
}

}  // namespace

std::span<const Case> ContainerCases() {
  static const Case cases[] = {
      {.name = "flac-blocks-truncation", .run = FlacTagsAndTruncation},
      {.name = "mp4-nested-box-bounds", .run = Mp4TagsAndMalformedBoxes},
      {.name = "mp4-wrongly-encoded", .run = Mp4WronglyEncodedTitle},
      {.name = "ogg-packets-truncation", .run = OggTagsAndPacketBounds},
      {.name = "reused-output-state", .run = ReusedTrackHasNoStaleMetadata}};
  return cases;
}

}  // namespace vw::tests
