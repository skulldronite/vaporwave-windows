// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "util/Log.h"

#include <windows.h>
#include <objbase.h>

#include <array>
#include <cstdio>
#include <exception>
#include <iostream>
#include <string_view>
#include <system_error>

namespace {

void ReportFailure(const char* message) noexcept {
  if (std::fputs(message, stderr) == EOF) OutputDebugStringA(message);
}

// Created before the first AppDataDir() call; never uses an inherited data-directory override.
class TestEnvironment {
 public:
  TestEnvironment() {
    GUID id{};
    vw::tests::Check(SUCCEEDED(CoCreateGuid(&id)), "create test directory identity");
    std::array<wchar_t, 40> name{};
    vw::tests::Check(StringFromGUID2(id, name.data(), static_cast<int>(name.size())) > 0,
                     "format identity");
    m_root =
        std::filesystem::temp_directory_path() / (std::wstring(L"vaporwave-core-") + name.data());
    vw::tests::Check(std::filesystem::create_directory(m_root),
                     "create unique temporary directory");
  }
  ~TestEnvironment() {
    // Fallback for an unexpected exception. Normal cleanup is explicit and checked below.
    try {
      std::error_code error;
      std::filesystem::remove_all(m_root, error);
      if (error) ReportFailure("Test fixture cleanup failed\n");
    } catch (...) {
      // Even the error-code filesystem overload can throw on allocation failure.
      ReportFailure("Test fixture cleanup threw an exception\n");
    }
  }
  TestEnvironment(const TestEnvironment&) = delete;
  TestEnvironment& operator=(const TestEnvironment&) = delete;
  TestEnvironment(TestEnvironment&&) = delete;
  TestEnvironment& operator=(TestEnvironment&&) = delete;

  void activate() const {
    vw::tests::Check(SetEnvironmentVariableW(L"VAPORWAVE_DATA_DIR", m_root.c_str()) != 0,
                     "isolate app data");
    vw::tests::Check(SetEnvironmentVariableW(L"VW_NOREG", L"1") != 0, "disable registration");
    vw::SetLogFile({});
    vw::tests::Check(vw::AppDataDir() == m_root, "core uses isolated data directory");
  }
  void cleanup() const {
    std::filesystem::remove_all(m_root);
    vw::tests::Check(!std::filesystem::exists(m_root), "remove temporary fixtures");
  }

 private:
  std::filesystem::path m_root;
};

int Run(std::string_view selected) {
  using namespace vw::tests;
  struct Suite {
    std::string_view name;
    std::span<const Case> (*cases)() = nullptr;
  };
  const Suite suites[] = {{.name = "queue", .cases = QueueCases},
                          {.name = "backup", .cases = BackupCases},
                          {.name = "userdata", .cases = UserDataCases},
                          {.name = "library", .cases = LibraryCases},
                          {.name = "text-lyrics", .cases = TextLyricsCases},
                          {.name = "tags", .cases = TagReaderCases},
                          {.name = "track-editor", .cases = TrackEditorCases},
                          {.name = "audio-primitives", .cases = AudioPrimitiveCases},
                          {.name = "audio-engine", .cases = AudioEngineCases},
                          {.name = "audio-protection", .cases = AudioProtectionCases},
                          {.name = "protection-advanced", .cases = ProtectionAdvancedCases},
                          {.name = "scanning", .cases = LibraryScanCases},
                          {.name = "controller", .cases = ControllerCases},
                          {.name = "containers", .cases = ContainerCases},
                          {.name = "codecs", .cases = CodecCases},
                          {.name = "covers", .cases = CoverCacheCases},
                          {.name = "accent", .cases = AccentCases},
                          {.name = "tempo", .cases = TempoCases},
                          {.name = "export-audio", .cases = ExportAudioCases},
                          {.name = "ui", .cases = UiCases},
                          {.name = "input-devices", .cases = InputDeviceCases},
                          {.name = "pad-input", .cases = PadInputCases},
                          {.name = "appearance", .cases = AppearanceCases},
                          {.name = "storage-pages", .cases = StoragePageCases},
                          {.name = "player-controls", .cases = PlayerControlCases},
                          {.name = "fields", .cases = FieldCases},
                          {.name = "i18n", .cases = I18nCases},
                          {.name = "language-ui", .cases = LanguageUiCases},
                          {.name = "fx-motion", .cases = FxMotionCases},
                          {.name = "lyric-motion", .cases = LyricMotionCases},
                          {.name = "spectrum-detail", .cases = SpectrumDetailCases},
                          {.name = "spectrum-response", .cases = SpectrumResponseCases}};
  int count = 0, failed = 0;
  for (const Suite& suite : suites) {
    if (selected != "all" && selected != suite.name) continue;
    for (const Case& test : suite.cases()) {
      ++count;
      try {
        test.run();
        std::cout << "PASS " << suite.name << '/' << test.name << '\n';
      } catch (const std::exception& error) {
        ++failed;
        std::cerr << "FAIL " << suite.name << '/' << test.name << ": " << error.what() << '\n';
      }
    }
  }
  Check(count > 0, "unknown or empty test suite");
  std::cout << count << " cases, " << failed << " failures\n";
  return failed == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, const char* const* argv) {
  try {
    vw::tests::Check(argc <= 2, "usage: VaporwaveTests [all|suite-name]");
    const TestEnvironment environment;
    environment.activate();
    const int result = Run(argc == 2 ? std::string_view(argv[1]) : "all");
    environment.cleanup();
    return result;
  } catch (const std::exception& error) {
    ReportFailure("Test runner failed: ");
    ReportFailure(error.what());
    ReportFailure("\n");
    return 1;
  } catch (...) {
    ReportFailure("Test runner failed with an unknown exception\n");
    return 1;
  }
}
