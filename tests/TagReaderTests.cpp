// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "library/TagReaderInternal.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace vw::tests {
namespace {

using Bytes = std::vector<uint8_t>;

void Append32(Bytes& bytes, uint32_t value) {
  for (unsigned int shift = 0; shift < 32; shift += 8)
    bytes.push_back(static_cast<uint8_t>((value >> shift) & 0xffu));
}

void AppendText(Bytes& bytes, std::string_view text) {
  bytes.insert(bytes.end(), text.begin(), text.end());
}

void AppendChunk(Bytes& bytes, std::string_view id, const Bytes& body) {
  AppendText(bytes, id);
  Append32(bytes, static_cast<uint32_t>(body.size()));
  bytes.insert(bytes.end(), body.begin(), body.end());
  if (body.size() % 2 != 0) bytes.push_back(0);
}

Bytes WavFixture() {
  Bytes chunks;
  const Bytes format{1, 0, 1, 0, 0x40, 0x1f, 0, 0, 0x80, 0x3e, 0, 0, 2, 0, 16, 0};
  AppendChunk(chunks, "fmt ", format);     // PCM mono, 8 kHz, 16 bit.
  AppendChunk(chunks, "JUNK", {1, 2, 3});  // Odd-size chunk exercises RIFF padding.
  Bytes info;
  AppendText(info, "INFO");
  AppendChunk(info, "INAM", {'N', 'i', 'g', 'h', 't', 0});
  AppendChunk(info, "IART", {'A', 'r', 't', 'i', 's', 't', 0});
  AppendChunk(info, "ICRD", {'2', '0', '2', '4', 0});
  AppendChunk(chunks, "LIST", info);
  AppendChunk(chunks, "data", Bytes(16000, 0));
  Bytes result;
  AppendText(result, "RIFF");
  Append32(result, static_cast<uint32_t>(chunks.size()) + 4);
  AppendText(result, "WAVE");
  result.insert(result.end(), chunks.begin(), chunks.end());
  return result;
}

void WavMetadataAndPadding() {
  const auto path = TestPath("metadata.WAV");
  const Bytes bytes = WavFixture();
  WriteBytes(path, bytes);
  Track track;
  Check(ReadTrackInfo(path, track), "read valid WAV with odd-sized unknown chunk");
  Check(track.title == "Night" && track.artist == "Artist" && track.year == 2024,
        "WAV INFO metadata");
  Check(track.format == "WAV" && track.channels == 1 && track.sampleRate == 8000 &&
            track.bitDepth == 16,
        "WAV technical metadata and case-insensitive extension");
  Near(track.durationSec, 1, 0.000001);
  Check(track.sizeBytes == bytes.size() && track.id != 0 && !track.searchBlob.empty(),
        "finalized file metadata");
}

void WavInvalidHeadersAndRates() {
  const auto path = TestPath("invalid.wav");
  const Bytes full = WavFixture();
  for (const size_t length : {size_t{0}, size_t{4}, size_t{11}, size_t{19}, size_t{35}}) {
    WriteBytes(path, std::span(full).first(length));
    Track track;
    Check(!ReadTrackInfo(path, track), "truncated WAV header rejected");
  }
  for (const size_t offset : {size_t{22}, size_t{24}}) {
    Bytes bytes = full;
    bytes[offset] = 0;
    bytes[offset + 1] = 0;
    if (offset == 24) {
      bytes[offset + 2] = 0;
      bytes[offset + 3] = 0;
    }
    WriteBytes(path, bytes);
    Track track;
    Check(!ReadTrackInfo(path, track), "zero channels or sample rate rejected");
  }
}

void Id3TextEncodingsAndSeparators() {
  const std::array<uint8_t, 5> utf8{3, 'A', 0, 'B', 0};
  Check(tags::DecodeId3Strings(utf8.data(), utf8.size()) == std::vector<std::string>({"A", "B"}),
        "UTF-8 ID3 multiple values");
  const std::array<uint8_t, 5> latin{0, 'c', 'a', 'f', 0xe9};
  Check(tags::DecodeId3Strings(latin.data(), latin.size()) == std::vector<std::string>({"café"}),
        "legacy ID3 encoding");
  const std::array<uint8_t, 7> little{1, 0xff, 0xfe, 'A', 0, 0, 0};
  const std::array<uint8_t, 5> big{2, 0, 'A', 0, 0};
  Check(tags::DecodeId3Strings(little.data(), little.size()) == std::vector<std::string>({"A"}) &&
            tags::DecodeId3Strings(big.data(), big.size()) == std::vector<std::string>({"A"}),
        "UTF-16 ID3 encodings");
  Check(tags::DecodeId3Strings(utf8.data(), 0).empty() &&
            tags::DecodeId3Strings(utf8.data(), utf8.size(), utf8.size()).empty(),
        "empty or exhausted ID3 values");
  Check(tags::SkipId3String(utf8.data(), utf8.size(), 1, 3) == 3,
        "skip single-byte terminated description");
  Check(tags::SkipId3String(little.data(), little.size(), 3, 1) == 7,
        "skip UTF-16 terminated description");
}

void Id3FramesAndTruncation() {
  // ID3v2.3 tag containing one five-byte title body, no audio required for frame parsing.
  const Bytes valid{'I', 'D', '3', 3, 0, 0, 0, 0, 0,   15,  'T', 'I', 'T',
                    '2', 0,   0,   0, 5, 0, 0, 3, 'S', 'o', 'n', 'g'};
  const auto path = TestPath("frames.mp3");
  WriteBytes(path, valid);
  {
    const tags::FileReader reader(path);
    const tags::Id3Tag tag = tags::ParseId3Header(reader);
    Check(tag.ok && tag.ver == 3 && tag.end == valid.size(), "ID3 header boundaries");
    int count = 0;
    tags::ForEachId3Frame(reader, tag, [&](const tags::Id3FrameInfo& frame) {
      ++count;
      Check(frame.id == "TIT2" && frame.size == 5 && frame.dataOff == 20, "ID3 frame location");
      return true;
    });
    Check(count == 1, "one complete ID3 frame");
  }
  Bytes truncated = valid;
  truncated.pop_back();
  WriteBytes(path, truncated);
  const tags::FileReader reader(path);
  int count = 0;
  tags::ForEachId3Frame(reader, tags::ParseId3Header(reader), [&](const tags::Id3FrameInfo&) {
    ++count;
    return true;
  });
  Check(count == 0, "incomplete ID3 frame never exposed");
  Check(tags::Deunsync({0xff, 0, 0xe0, 0xff}) == Bytes({0xff, 0xe0, 0xff}),
        "ID3 unsynchronization removed");
  Check(tags::MapV22("TT2") == "TIT2" && tags::MapV22("XYZ") == "XYZ",
        "old ID3 identifiers normalized");
}

void VorbisCommentsAndMalformedLengths() {
  Bytes bytes;
  Append32(bytes, 0);  // Empty vendor.
  const std::vector<std::string> entries{"title= Night ", "artist=Alice",     "ARTIST=Bob",
                                         "ALBUM=Record",  "TRACKNUMBER=3/12", "DISC=2",
                                         "DATE=2024-10",  "LYRICS=Words"};
  Append32(bytes, static_cast<uint32_t>(entries.size()));
  for (const std::string& entry : entries) {
    Append32(bytes, static_cast<uint32_t>(entry.size()));
    AppendText(bytes, entry);
  }
  tags::Comments comments;
  Check(tags::ParseVorbisComments(bytes.data(), bytes.size(), comments), "parse Vorbis comments");
  Track track;
  tags::ApplyComments(comments, track);
  Check(track.title == "Night" && track.artist == "Alice, Bob" && track.album == "Record",
        "comment fields mapped");
  Check(track.trackNo == 3 && track.discNo == 2 && track.year == 2024 && track.hasLyrics,
        "numeric fields and lyrics");
  tags::Comments invalid;
  const Bytes badVendor{0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0};
  Check(!tags::ParseVorbisComments(badVendor.data(), badVendor.size(), invalid),
        "oversized vendor rejected");
  const Bytes badEntry{0, 0, 0, 0, 1, 0, 0, 0, 0xff, 0xff, 0xff, 0xff};
  tags::ParseVorbisComments(badEntry.data(), badEntry.size(), invalid);
  Check(invalid.empty(), "out-of-bounds comment not emitted");
  Check(!tags::ParseVorbisComments(bytes.data(), 7, invalid), "truncated comment header rejected");
}

// Old taggers store Windows-1252 bytes where UTF-8 belongs.
void WronglyEncodedTextIsRepaired() {
  const std::array<uint8_t, 5> id3{3, 'C', 'a', 'f', 0xe9};
  Check(tags::DecodeId3Strings(id3.data(), id3.size()) == std::vector<std::string>({"Café"}),
        "ID3 text marked UTF-8 but holding Windows-1252");
  Bytes bytes;
  Append32(bytes, 0);
  Append32(bytes, 1);
  Append32(bytes, 10);
  AppendText(bytes, "TITLE=Caf\xe9");
  tags::Comments comments;
  Check(tags::ParseVorbisComments(bytes.data(), bytes.size(), comments) && comments.size() == 1 &&
            comments[0].second == "Café",
        "Vorbis comment holding Windows-1252");
}

void FileAndCoverBounds() {
  const auto path = TestPath("cover-bytes.bin");
  const Bytes content{10, 20, 30, 40, 50};
  WriteBytes(path, content);
  Track track;
  track.path = PathToUtf8(path);
  track.cover.offset = 1;
  track.cover.size = 3;
  Check(ReadCoverBytes(track) == Bytes({20, 30, 40}), "embedded cover byte range");
  track.cover.offset = std::numeric_limits<uint64_t>::max();
  Check(ReadCoverBytes(track).empty(), "invalid cover offset rejected");
  track.cover.externalPath = PathToUtf8(path);
  Check(ReadCoverBytes(track) == content, "external cover takes precedence");
  const tags::FileReader reader(path);
  std::array<uint8_t, 2> buffer{};
  Check(!reader.read(4, buffer.data(), buffer.size()) && !reader.read(6, buffer.data(), 0),
        "file range overflow rejected");
  Check(reader.bytes(3, 99) == Bytes({40, 50}), "byte request clamps to remaining file");
}

// One Ogg packet written as pages of at most 255 segments (a page's checksum is not checked).
void AppendOggPacket(Bytes& out, const Bytes& packet, uint32_t& sequence, uint64_t granule) {
  Bytes lacing(packet.size() / 255, 255);
  lacing.push_back(static_cast<uint8_t>(packet.size() % 255));
  size_t used = 0;
  for (size_t first = 0; first < lacing.size(); first += 255) {
    size_t const count = std::min<size_t>(255, lacing.size() - first);
    size_t body = 0;
    for (size_t i = 0; i < count; ++i)
      body += lacing[first + i];
    bool const last = first + count == lacing.size();
    uint64_t const gp = last ? granule : ~uint64_t{0};
    AppendText(out, "OggS");
    out.push_back(0);
    out.push_back(first == 0 ? 0 : 1);
    Append32(out, static_cast<uint32_t>(gp & 0xffffffffu));
    Append32(out, static_cast<uint32_t>(gp >> 32u));
    Append32(out, 1);
    Append32(out, sequence++);
    Append32(out, 0);
    out.push_back(static_cast<uint8_t>(count));
    out.insert(out.end(), lacing.begin() + static_cast<std::ptrdiff_t>(first),
               lacing.begin() + static_cast<std::ptrdiff_t>(first + count));
    out.insert(out.end(), packet.begin() + static_cast<std::ptrdiff_t>(used),
               packet.begin() + static_cast<std::ptrdiff_t>(used + body));
    used += body;
  }
}

Bytes VorbisCommentPacket(const std::vector<std::string>& entries) {
  Bytes packet{3};
  AppendText(packet, "vorbis");
  Append32(packet, 3);
  AppendText(packet, "vw!");
  Append32(packet, static_cast<uint32_t>(entries.size()));
  for (const std::string& entry : entries) {
    Append32(packet, static_cast<uint32_t>(entry.size()));
    AppendText(packet, entry);
  }
  packet.push_back(1);  // framing bit
  return packet;
}

// identification, comment and one audio packet whose page says the stream is 2 s long
Bytes OggFixture(const Bytes& comment) {
  Bytes ident{1};
  AppendText(ident, "vorbis");
  Append32(ident, 0);
  ident.push_back(2);      // channels
  Append32(ident, 44100);  // sample rate
  ident.resize(30, 0);
  Bytes out;
  uint32_t sequence = 0;
  AppendOggPacket(out, ident, sequence, 0);
  AppendOggPacket(out, comment, sequence, 0);
  AppendOggPacket(out, Bytes(10, 0), sequence, 88200);
  return out;
}

void OggTagsAndDuration() {
  const auto path = TestPath("tags.ogg");
  WriteBytes(path, OggFixture(VorbisCommentPacket({"TITLE=Song", "ARTIST=Band"})));
  Track track;
  Check(tags::ReadOgg(tags::FileReader(path), track), "read valid Ogg Vorbis");
  Check(track.title == "Song" && track.artist == "Band", "Ogg comments applied");
  Check(track.sampleRate == 44100 && track.channels == 2, "Ogg stream format");
  Near(track.durationSec, 2, 0.000001);
}

// A comment packet over the 8 MB limit (big embedded art) is skipped, not fatal.
void OggOversizeCommentIsSkipped() {
  const auto path = TestPath("oversize.ogg");
  std::string const art =
      "METADATA_BLOCK_PICTURE=" + std::string(static_cast<size_t>(9u * 1024 * 1024), 'a');
  WriteBytes(path, OggFixture(VorbisCommentPacket({"TITLE=Song", art})));
  Track track;
  Check(tags::ReadOgg(tags::FileReader(path), track), "an oversize comment packet is not fatal");
  Check(track.title.empty() && track.artist.empty(), "oversize packet tags are left out");
  Check(track.sampleRate == 44100 && track.channels == 2, "stream format still read");
  Near(track.durationSec, 2, 0.000001);
  const auto cut = TestPath("oversize-cut.ogg");
  Bytes const whole = OggFixture(VorbisCommentPacket({"TITLE=Song", art}));
  WriteBytes(cut, std::span(whole).first(whole.size() / 2));
  Track partial;
  Check(!tags::ReadOgg(tags::FileReader(cut), partial), "a file cut inside the packet is rejected");
}

// Two MPEG-1 Layer III frames (44.1 kHz, 128 kbit/s, stereo): 417 bytes each.
Bytes TwoMp3Frames() {
  Bytes frames;
  for (int i = 0; i < 2; ++i) {
    frames.insert(frames.end(), {0xFF, 0xFB, 0x90, 0x00});
    frames.resize(frames.size() + 413, 0);
  }
  return frames;
}

void Mp3WithoutFramesIsOnlyRejectedByTheScanner() {
  const Bytes tagOnly{'I', 'D', '3', 3, 0, 0, 0, 0, 0,   15,  'T', 'I', 'T',
                      '2', 0,   0,   0, 5, 0, 0, 3, 'S', 'o', 'n', 'g'};
  Bytes tagAndPadding = tagOnly;  // more audio than the search window covers: cannot be judged
  tagAndPadding.resize(tagOnly.size() + 70000, 0);
  Bytes tagAndFrames = tagOnly;
  Bytes const frames = TwoMp3Frames();
  tagAndFrames.insert(tagAndFrames.end(), frames.begin(), frames.end());
  struct Fixture {
    const char* name = nullptr;
    Bytes bytes;
    bool scannerAccepts = false;
  };
  const Fixture fixtures[] = {
      {.name = "tag-only.mp3", .bytes = tagOnly, .scannerAccepts = false},
      {.name = "not-audio.mp3", .bytes = Bytes{'n', 'o', 'p', 'e'}, .scannerAccepts = false},
      {.name = "padded.mp3", .bytes = tagAndPadding, .scannerAccepts = true},
      {.name = "real.mp3", .bytes = tagAndFrames, .scannerAccepts = true}};
  for (const Fixture& c : fixtures) {
    const auto path = TestPath(c.name);
    WriteBytes(path, c.bytes);
    Track direct;
    Check(ReadTrackInfo(path, direct), "a file opened directly is always accepted");
    Track scanned;
    Check(ReadTrackInfo(path, scanned, true) == c.scannerAccepts,
          "the scanner only drops an .mp3 with no frame in a fully searched file");
  }
  Track real;
  Check(ReadTrackInfo(TestPath("real.mp3"), real, true), "frames found");
  Check(real.sampleRate == 44100 && real.channels == 2 && real.title == "Song",
        "frame header and tag read");
}

void InvalidContainersAndMissingFiles() {
  for (const std::string_view name : {"bad.flac", "bad.m4a", "bad.ogg", "unsupported.txt"}) {
    const auto path = TestPath(name);
    WriteText(path, "bad");
    Track track;
    Check(!ReadTrackInfo(path, track), "invalid or unsupported container rejected");
  }
  Track missing;
  Check(!ReadTrackInfo(TestPath("does-not-exist.wav"), missing), "missing file rejected");
  Check(IsScannableExtension(L".flac") && !IsScannableExtension(L".aac") &&
            IsPlayableExtension(L".aac") && !IsPlayableExtension(L".txt"),
        "scanner and direct-open extension policies");
  Check(tags::BitrateKbps(16000, 1) == 128 && tags::BitrateKbps(16000, 0) == 0 &&
            tags::BitrateKbps(16000, std::numeric_limits<double>::quiet_NaN()) == 0,
        "bitrate calculation handles absent and invalid duration");
}

}  // namespace

std::span<const Case> TagReaderCases() {
  static const Case cases[] = {
      {.name = "wav-metadata-padding", .run = WavMetadataAndPadding},
      {.name = "wav-invalid-headers-rates", .run = WavInvalidHeadersAndRates},
      {.name = "id3-encodings", .run = Id3TextEncodingsAndSeparators},
      {.name = "id3-frames-truncation", .run = Id3FramesAndTruncation},
      {.name = "vorbis-comments-lengths", .run = VorbisCommentsAndMalformedLengths},
      {.name = "ogg-tags-duration", .run = OggTagsAndDuration},
      {.name = "ogg-oversize-comment", .run = OggOversizeCommentIsSkipped},
      {.name = "mp3-without-frames", .run = Mp3WithoutFramesIsOnlyRejectedByTheScanner},
      {.name = "wrongly-encoded-text", .run = WronglyEncodedTextIsRepaired},
      {.name = "file-cover-bounds", .run = FileAndCoverBounds},
      {.name = "invalid-containers", .run = InvalidContainersAndMissingFiles}};
  return cases;
}

}  // namespace vw::tests
