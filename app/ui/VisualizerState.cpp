// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/VisualizerTuning.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>
namespace cr {
namespace {
float& PreviewWidth() {
  static float value = 1280;
  return value;
}
float& Expansion() {
  static float value = 0;
  return value;
}
}  // namespace
vw::VisualizerPreferences& VisualizerPreferences() {
  static vw::VisualizerPreferences fallback;
  return HasCtl() ? Ctl().user.settings.visualizer : fallback;
}
VisualizerMode& LiveVisualizerMode() {
  return VisualizerPreferences().selected;
}
vw::VisualizerPreset& LiveVisualizerPreset() {
  auto& p = VisualizerPreferences();
  return p.profiles[static_cast<size_t>(p.selected)];
}
VisualizerTuning& LiveVisualizerTuning(bool preview) {
  return LiveVisualizerPreset().views[preview ? 0 : 1];
}
VisualizerTuning VisualizerDefaults(VisualizerMode mode, bool preview) {
  return vw::VisualizerFactory(mode).views[preview ? 0 : 1];
}
const wchar_t* VisualizerModeName(VisualizerMode mode) {
  return mode == VisualizerMode::Resonance ? TrP(L"Resonance") : TrP(L"Alternative");
}
int VisualizerBarCount(float previewWidth, float multiplier) {
  int const original = std::clamp(static_cast<int>(previewWidth / 16), 16, 256);
  return std::clamp(static_cast<int>(std::lround(static_cast<float>(original) * 0.83f *
                                                 std::clamp(multiplier, 0.25f, 4.0f))),
                    16, 256);
}
void SetVisualizerPreviewWidth(float width) {
  PreviewWidth() = std::max(1.0f, width);
}
float VisualizerPreviewWidth() {
  return PreviewWidth();
}
void SetVisualizerExpansion(float amount) {
  Expansion() = std::clamp(amount, 0.0f, 1.0f);
}
VisualizerTuning RenderVisualizerTuning() {
  auto const& views = LiveVisualizerPreset().views;
  VisualizerTuning result;
  auto const mix = [&](float VisualizerTuning::* field) {
    result.*field = std::lerp(views[0].*field, views[1].*field, Expansion());
  };
  for (auto const field :
       {&VisualizerTuning::height, &VisualizerTuning::variation, &VisualizerTuning::rise,
        &VisualizerTuning::fall, &VisualizerTuning::flutter, &VisualizerTuning::fullness,
        &VisualizerTuning::blend, &VisualizerTuning::width})
    mix(field);
  return result;
}
bool& PreviewVisualizerTuningOpen() {
  static bool open = false;
  return open;
}
bool& ExpandedVisualizerTuningOpen() {
  static bool open = false;
  return open;
}
void SaveVisualizerEdit() {
  VisualizerPreferences().edited = true;
  if (HasCtl()) Ctl().user.markDirty();
}
}  // namespace cr
