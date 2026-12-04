#pragma once

#include <filesystem>
#include <source_location>
#include <span>
#include <string_view>

namespace vw::tests {

struct Case {
  std::string_view name;
  void (*run)() = nullptr;
};

// Checks remain active in Release builds. A failed prerequisite stops only its own case.
void Check(bool condition, std::string_view message,
           std::source_location location = std::source_location::current());
void Near(double actual, double expected, double tolerance,
          std::source_location location = std::source_location::current());
void WriteText(const std::filesystem::path& path, std::string_view text);
void WriteBytes(const std::filesystem::path& path, std::span<const unsigned char> bytes);
std::string ReadText(const std::filesystem::path& path);
std::filesystem::path TestPath(std::string_view name);

std::span<const Case> QueueCases();
std::span<const Case> UserDataCases();
std::span<const Case> LibraryCases();
std::span<const Case> TextLyricsCases();
std::span<const Case> TagReaderCases();
std::span<const Case> AudioPrimitiveCases();
std::span<const Case> AudioEngineCases();
std::span<const Case> LibraryScanCases();
std::span<const Case> ControllerCases();
std::span<const Case> ContainerCases();
std::span<const Case> CodecCases();
std::span<const Case> UiCases();

}  // namespace vw::tests
