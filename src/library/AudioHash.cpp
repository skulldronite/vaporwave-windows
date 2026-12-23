// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/AudioHash.h"

#include "util/I18n.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <format>
#include <fstream>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace vw {
namespace {

void Require(bool ok, const std::string& message) {
  if (!ok) throw std::runtime_error(message);
}

std::wstring Extension(const std::filesystem::path& path) {
  auto ext = path.extension().wstring();
  std::ranges::transform(ext, ext.begin(),
                         [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
  return ext;
}

// Independently verify audio payload bytes, ignoring metadata containers. Hashing is
// streamed, including for multi-gigabyte lossless files. Reject layouts we cannot verify.
class Payload {
 public:
  Payload(Payload&&) = delete;
  Payload& operator=(Payload&&) = delete;
  explicit Payload(const std::filesystem::path& path) : in(path, std::ios::binary) {
    Require(in.good(), Tr("Could not read audio for verification."));
    in.seekg(0, std::ios::end);
    size = static_cast<uint64_t>(in.tellg());
    Require(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0,
            Tr("Could not initialise audio verification."));
    if (BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) < 0) {
      BCryptCloseAlgorithmProvider(algorithm, 0);
      algorithm = nullptr;
      throw std::runtime_error(Tr("Could not initialise audio verification."));
    }
  }
  ~Payload() {
    if (hash != nullptr) BCryptDestroyHash(hash);
    if (algorithm != nullptr) BCryptCloseAlgorithmProvider(algorithm, 0);
  }
  Payload(const Payload&) = delete;
  Payload& operator=(const Payload&) = delete;
  std::vector<uint8_t> read(uint64_t at, size_t count) {
    Require(at <= size && count <= size - at, Tr("Malformed audio container."));
    in.clear();
    in.seekg(static_cast<std::streamoff>(at));
    std::vector<uint8_t> result(count);
    in.read(reinterpret_cast<char*>(result.data()), static_cast<std::streamsize>(count));
    Require(in.good(), Tr("Could not read the complete audio container."));
    return result;
  }
  void add(uint64_t at, uint64_t length) {
    Require(length != 0 && at <= size && length <= size - at, Tr("Invalid audio payload."));
    while (length != 0u) {
      auto const count = static_cast<size_t>(
          std::min<uint64_t>(length, static_cast<const unsigned long long>(1024 * 1024)));
      auto bytes = read(at, count);
      Require(BCryptHashData(hash, bytes.data(), static_cast<ULONG>(count), 0) >= 0,
              Tr("Audio verification failed."));
      at += count;
      length -= count;
      total += count;
    }
  }
  std::array<uint8_t, 32> finish() {
    Require(total > 0, Tr("This file has no verifiable audio payload."));
    std::array<uint8_t, 32> result{};
    Require(BCryptFinishHash(hash, result.data(), static_cast<ULONG>(result.size()), 0) >= 0,
            Tr("Audio verification failed."));
    return result;
  }
  uint64_t size = 0, total = 0;

 private:
  std::ifstream in;
  BCRYPT_ALG_HANDLE algorithm = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
};
uint64_t Integer(const std::vector<uint8_t>& b, size_t offset, size_t n, bool little = false) {
  uint64_t result = 0;
  for (size_t i = 0; i < n; ++i)
    result = (result << 8U) | b[offset + (little ? n - i - 1 : i)];
  return result;
}
bool Is(const std::vector<uint8_t>& bytes, size_t at, const char* text, size_t n = 4) {
  return bytes.size() >= at + n &&
         std::equal(text, text + n, bytes.begin() + static_cast<ptrdiff_t>(at));
}
// Ogg: the header packets (tags included) sit on pages whose granule position is 0, and audio
// starts on a fresh page. Only the bodies of the later pages are the audio; page numbers change
// on a retag.
void AddOggAudio(Payload& p) {
  uint64_t at = 0;
  while (at < p.size) {
    auto const head = p.read(at, 27);
    Require(Is(head, 0, "OggS"), Tr("Invalid audio payload."));
    auto const segments = p.read(at + 27, head[26]);
    uint64_t const body = std::accumulate(segments.begin(), segments.end(), uint64_t{0});
    uint64_t const start = at + 27 + segments.size();
    if (Integer(head, 6, 8, true) != 0 && body != 0) p.add(start, body);
    at = start + body;
  }
}

std::string Hex(const std::array<uint8_t, 32>& digest) {
  std::string out;
  for (uint8_t const byte : digest)
    out += std::format("{:02x}", byte);
  return out;
}

}  // namespace

std::pair<std::array<uint8_t, 32>, uint64_t> AudioHash(const std::filesystem::path& path) {
  Payload p(path);
  auto const ext = Extension(path);
  if (ext == L".mp3" || ext == L".flac") {
    uint64_t start = 0;
    auto head = p.read(0, 10);
    if (Is(head, 0, "ID3", 3)) {
      Require(head[3] >= 2 && head[3] <= 4, Tr("Unsupported ID3 version."));
      start = 10;
      for (size_t i = 6; i < 10; ++i) {
        Require(head[i] < 128, Tr("Invalid ID3 size."));
      }
      start += (uint64_t{head[6]} << 21U) | (uint64_t{head[7]} << 14U) | (uint64_t{head[8]} << 7U) |
               head[9];
      if (head[3] == 4 && ((head[5] & 16U) != 0)) start += 10;
    }
    if (ext == L".flac") {
      Require(Is(p.read(start, 4), 0, "fLaC"), Tr("Invalid FLAC header."));
      start += 4;
      bool last = false;
      while (!last) {
        auto block = p.read(start, 4);
        last = (block[0] & 128U) != 0;
        start += 4 + Integer(block, 1, 3);
        Require(start <= p.size, Tr("Invalid FLAC metadata block."));
      }
      p.add(start, p.size - start);
    } else {
      uint64_t end = p.size;
      if (end >= 128 && Is(p.read(end - 128, 3), 0, "TAG", 3)) end -= 128;
      if (end >= 32) {
        auto const footer = p.read(end - 32, 32);
        if (Is(footer, 0, "APETAGEX", 8)) {
          auto const length = Integer(footer, 12, 4, true);
          Require(length >= 32 && length <= end, Tr("Invalid APE tag."));
          end -= length;
          if (end >= 32 && Is(p.read(end - 32, 8), 0, "APETAGEX", 8)) end -= 32;
        }
      }
      Require(start < end, Tr("Invalid MP3 audio extent."));
      p.add(start, end - start);
    }
  } else if (ext == L".wav") {
    auto const header = p.read(0, 12);
    Require(Is(header, 0, "RIFF") && Is(header, 8, "WAVE"),
            Tr("Only standard RIFF WAV files can be edited."));
    Require(Integer(header, 4, 4, true) + 8 == p.size, Tr("Incomplete or nonstandard WAV file."));
    uint64_t at = 12;
    while (at < p.size) {
      auto const chunk = p.read(at, 8);
      auto const length = Integer(chunk, 4, 4, true);
      Require(length <= p.size - at - 8, Tr("Invalid WAV chunk."));
      if (Is(chunk, 0, "data")) p.add(at + 8, length);
      at += 8 + length + (length & 1U);
      Require(at <= p.size, Tr("Invalid WAV padding."));
    }
  } else if (ext == L".ogg" || ext == L".oga" || ext == L".opus") {
    AddOggAudio(p);
  } else {
    uint64_t at = 0;
    int movies = 0;
    while (at < p.size) {
      auto const box = p.read(at, 8);
      auto length = Integer(box, 0, 4);
      uint64_t header = 8;
      if (length == 1) {
        length = Integer(p.read(at + 8, 8), 0, 8);
        header = 16;
      } else if (length == 0)
        length = p.size - at;
      Require(length >= header && length <= p.size - at, Tr("Invalid MP4 box."));
      Require(!Is(box, 4, "moof"), Tr("Fragmented MP4 editing is not supported."));
      if (Is(box, 4, "moov")) ++movies;
      if (Is(box, 4, "mdat")) p.add(at + header, length - header);
      at += length;
    }
    Require(movies == 1, Tr("Unsupported MP4 movie layout."));
  }
  return {p.finish(), p.total};
}

std::string AudioFingerprint(const std::filesystem::path& path) {
  try {
    return Hex(AudioHash(path).first);
  } catch (const std::exception&) {
    // a format whose layout is not understood: identical files still match
    try {
      Payload whole(path);
      whole.add(0, whole.size);
      return Hex(whole.finish());
    } catch (const std::exception&) {
      return {};
    }
  }
}

}  // namespace vw
