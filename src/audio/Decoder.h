// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
#include <memory>
#include <string>

namespace vw {

// A source of 32-bit float, interleaved stereo PCM at a fixed output rate. Used only from the
// engine's decoder thread (never from the audio callback).
class IDecoder {
 public:
  IDecoder() = default;
  IDecoder(const IDecoder&) = delete;
  IDecoder& operator=(const IDecoder&) = delete;
  IDecoder(IDecoder&&) = delete;
  IDecoder& operator=(IDecoder&&) = delete;
  virtual ~IDecoder() = default;
  virtual bool open(const std::wstring& path, uint32_t outRate) = 0;
  // Reads up to `frames` frames. Returns 0 at the end of the stream (or on a fatal read error).
  virtual size_t read(float* dst, size_t frames) = 0;
  // Export distinguishes a decoder failure from normal end-of-stream.
  [[nodiscard]] virtual bool readFailed() const { return false; }
  // Seeks to a frame index counted at the output rate.
  virtual bool seek(uint64_t frame) = 0;
  // Length in frames at the output rate, or 0 when it cannot be determined cheaply.
  [[nodiscard]] virtual uint64_t totalFrames() const = 0;
};

// Picks the decoder by file extension: MP3/FLAC/WAV via miniaudio, OGG via stb_vorbis, everything
// else (M4A, AAC, WMA, ...) through Windows Media Foundation, which carries the platform's codec
// licences.
std::unique_ptr<IDecoder> CreateDecoderFor(const std::wstring& path);
// Shared by the extension dispatcher and Media Foundation implementation.
std::unique_ptr<IDecoder> CreateMediaFoundationDecoder();

}  // namespace vw
