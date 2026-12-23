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

// Says in the debugger that a line could not be written.
void LogFailed() noexcept;

// Never throws, so destructors and failure paths can use it.
template <class... Args>
void Log(std::format_string<Args...> format, Args&&... args) noexcept {
  try {
    WriteLog(std::format(format, std::forward<Args>(args)...));
  } catch (...) {
    LogFailed();
  }
}

// An empty path sends logging to stdout.
void SetLogFile(const std::filesystem::path& file);
}  // namespace vw
