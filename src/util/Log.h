// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <filesystem>
#include <format>
#include <string_view>
#include <utility>

namespace vw {
std::filesystem::path AppDataDir();

// Writes a line to the session log and the debugger. Thread safe.
void WriteLog(std::string_view message);

template <class... Args>
void Log(std::format_string<Args...> format, Args&&... args) {
  WriteLog(std::format(format, std::forward<Args>(args)...));
}

// An empty path sends logging to stdout.
void SetLogFile(const std::filesystem::path& file);
}  // namespace vw
