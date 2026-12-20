// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Small decoded covers kept on disk (%APPDATA%\Vaporwave\cover-cache), so a later run, or a picture
// the memory cache dropped, costs a read of a few KB from the local disk instead of opening the
// audio file (a network share, often) and decoding its full-size picture again.
//
// An entry is named after a signature of where the picture came from (file, byte range, file time,
// size asked for), so a changed file simply stops matching and its old entry ages out. Any thread.
#include "gfx/Image.h"

#include <filesystem>
#include <string>

namespace cr {

// Row thumbnails, group cards and detail headers retain their own appropriate resolution.
// Full-screen artwork stays in memory only. The disk budget is shared across all sizes/sources.
inline constexpr UINT kCoverDiskMaxPx = 320;
enum class CoverUse : uint8_t { Global, Albums, Artists, Genres, Playlists };
// A picture stays a single disk entry even when several pages use it.
void CoverDiskClaim(const std::filesystem::path& dir, const std::string& signature, CoverUse use,
                    const std::string& memoryKey = {});
void CoverDiskFlushClaims(const std::filesystem::path& dir);
bool CoverDiskClearCategory(const std::filesystem::path& dir, CoverUse use);

// What a cached picture is checked against: the audio file, the byte range of its cover, the
// file's time, and the size asked for.
[[nodiscard]] std::string CoverSignature(const std::string& path, uint64_t offset, uint32_t size,
                                         int64_t mtime, int px);

// true and `out` filled when the entry exists and is intact (pixels, size and dominant colour)
[[nodiscard]] bool CoverDiskLoad(const std::filesystem::path& dir, const std::string& signature,
                                 DecodedImage& out);
// Writes (replaces) the entry atomically; failures are ignored (the cache is only a speed-up).
// Optional user limit: checked after each MiB written, trimmed to 75%; zero is unlimited.
void CoverDiskStore(const std::filesystem::path& dir, const std::string& signature,
                    const DecodedImage& img, uint64_t generation = UINT64_MAX);

// Shared disk policy. Zero bytes means unlimited; generation fences in-flight pre-clear writes.
void CoverDiskSetLimit(uint64_t bytes);
uint64_t CoverDiskGeneration();
void CoverDiskTrim(const std::filesystem::path& dir);
bool CoverDiskClear(const std::filesystem::path& dir);

// The folder the app uses.
[[nodiscard]] std::filesystem::path CoverDiskDir();

}  // namespace cr
