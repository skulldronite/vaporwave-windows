// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include <filesystem>
#include <source_location>
#include <span>
#include <string_view>

namespace cr {
class Widget;
class Window;
}  // namespace cr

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
std::span<const Case> BackupCases();
// single checks that live in a file of their own
void VisualizerPersistenceChecks();
void BackgroundExportChecks();
void NetworkProfileChecks();
void AccentRoleMotionChecks();
void BackgroundExportUiChecks();
void CancelledScrollDragChecks();
void CardPressChecks();
void CompareVisualizerControls(const cr::Window& window, cr::Widget& panel);
void HeartMotionChecks();
void LiveQueueColourChecks();
void NumberSignAnimationChecks();
void ProtectionSettingsUiChecks();
void QueueEntryMotionChecks();
void RecycledRowHoverChecks();
void SeekGlideChecks();
void TappedFieldAcceptsTyping();
void ControllerKeyboardButtons();
void SearchHistoryMotionChecks();
void SearchTitleMotionChecks();
void SortPillMotionChecks();
void SteppedControlAnimationChecks();
void TouchHoverChecks();
void TouchScrollBarChecks();
void TrackCurrentMotionChecks();
void VisualizerColourChecks();
void WindowIconChecks();
std::span<const Case> UserDataCases();
std::span<const Case> LibraryCases();
std::span<const Case> TextLyricsCases();
std::span<const Case> TagReaderCases();
std::span<const Case> TrackEditorCases();
std::span<const Case> AudioPrimitiveCases();
std::span<const Case> AudioEngineCases();
std::span<const Case> AudioProtectionCases();
std::span<const Case> ProtectionAdvancedCases();
std::span<const Case> LibraryScanCases();
std::span<const Case> ControllerCases();
std::span<const Case> ContainerCases();
std::span<const Case> CodecCases();
std::span<const Case> CoverCacheCases();
std::span<const Case> AccentCases();
std::span<const Case> TempoCases();
std::span<const Case> ExportAudioCases();
std::span<const Case> UiCases();
std::span<const Case> InputDeviceCases();
std::span<const Case> PadInputCases();
std::span<const Case> AppearanceCases();
std::span<const Case> StoragePageCases();
std::span<const Case> PlayerControlCases();
std::span<const Case> FieldCases();
std::span<const Case> I18nCases();
std::span<const Case> LanguageUiCases();
std::span<const Case> FxMotionCases();
std::span<const Case> LyricMotionCases();
std::span<const Case> SpectrumDetailCases();
std::span<const Case> SpectrumResponseCases();

}  // namespace vw::tests
