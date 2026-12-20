// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

namespace cr {
struct StorageUsage {
  // Artwork cache, library index, settings/custom art/logs. User music is never traversed.
  std::array<uint64_t, 3> bytes{};
  // Global artwork, then Albums/Artists/Genres/Playlists. Shared group bytes split once.
  std::array<uint64_t, 5> artwork{};
  uint64_t capacity = 0;
  bool complete = true;
  uint64_t total() const { return bytes[0] + bytes[1] + bytes[2]; }
};
StorageUsage ReadStorageUsage(const std::filesystem::path& root);
std::wstring StorageSize(uint64_t bytes);
}  // namespace cr

