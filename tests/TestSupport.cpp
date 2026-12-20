// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"

#include "util/Log.h"

#include <cmath>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace vw::tests {

void Check(bool condition, std::string_view message, std::source_location location) {
  if (!condition)
    throw std::runtime_error(
        std::format("{}:{}: {}", location.file_name(), location.line(), message));
}

void Near(double actual, double expected, double tolerance, std::source_location location) {
  Check(std::isfinite(actual) && std::abs(actual - expected) <= tolerance,
        std::format("expected {} within {}, got {}", expected, tolerance, actual), location);
}

void WriteText(const std::filesystem::path& path, std::string_view text) {
  std::ofstream file(path, std::ios::binary);
  Check(file.is_open(), "open fixture for writing");
  file.write(text.data(), static_cast<std::streamsize>(text.size()));
  file.close();
  Check(!file.fail(), "finish writing fixture");
}

void WriteBytes(const std::filesystem::path& path, std::span<const unsigned char> bytes) {
  WriteText(path, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
}

std::string ReadText(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  Check(file.is_open(), "open fixture for reading");
  const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  Check(!file.bad(), "read fixture");
  return text;
}

std::filesystem::path TestPath(std::string_view name) {
  return AppDataDir() / std::filesystem::path(name);
}

}  // namespace vw::tests
