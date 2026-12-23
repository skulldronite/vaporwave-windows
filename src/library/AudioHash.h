// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>

namespace vw {

// SHA-256 and length of the audio data alone (tags and cover art left out). Throws for a file whose
// layout cannot be read; MP3, FLAC, WAV, MP4 and Ogg are understood.
std::pair<std::array<uint8_t, 32>, uint64_t> AudioHash(const std::filesystem::path& path);
// The same as hex text, falling back to the whole file; empty when the file cannot be read.
std::string AudioFingerprint(const std::filesystem::path& path);

}  // namespace vw
