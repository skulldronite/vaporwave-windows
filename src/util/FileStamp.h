// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
#include <filesystem>

namespace vw {
// A file's size and time, to notice that it changed between two looks.
struct FileStamp {
  uintmax_t size = 0;
  std::filesystem::file_time_type modified;
  [[nodiscard]] static FileStamp Of(const std::filesystem::path& path) {
    return {.size = std::filesystem::file_size(path),
            .modified = std::filesystem::last_write_time(path)};
  }
  bool operator==(const FileStamp&) const = default;
};
}  // namespace vw
