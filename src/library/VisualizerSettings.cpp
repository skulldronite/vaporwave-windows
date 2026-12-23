// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/VisualizerSettings.h"

#include <cmath>

namespace vw {
VisualizerPreset VisualizerFactory(VisualizerProfile profile) {
  VisualizerPreset preset;
  if (profile == VisualizerProfile::Resonance) {
    preset.views[0] = {
        .rise = 15, .fall = 115, .flutter = 20, .fullness = 35, .blend = 25, .width = 2};
    preset.views[1] = {
        .rise = 20, .fall = 110, .flutter = 20, .fullness = 40, .blend = 25, .width = 1};
  }
  return preset;
}
VisualizerPreferences::VisualizerPreferences()
    : profiles{VisualizerFactory(VisualizerProfile::Resonance),
               VisualizerFactory(VisualizerProfile::Alternative)},
      previous(profiles) {}
bool VisualizerDiffers(const VisualizerPreset& a, const VisualizerPreset& b,
                       VisualizerProfile profile) {
  auto const different = [](float x, float y) { return std::abs(x - y) > 0.0001f; };
  if (different(a.bars, b.bars)) return true;
  for (size_t i = 0; i < a.views.size(); ++i) {
    auto const& x = a.views[i];
    auto const& y = b.views[i];
    if (different(x.rise, y.rise) || different(x.fall, y.fall)) return true;
    if (profile == VisualizerProfile::Alternative) {
      if (different(x.height, y.height) || different(x.variation, y.variation)) return true;
    } else if (different(x.flutter, y.flutter) || different(x.fullness, y.fullness) ||
               different(x.blend, y.blend) || different(x.width, y.width))
      return true;
  }
  return false;
}
void CloseVisualizerSession(VisualizerPreferences& preferences) {
  if (!preferences.edited) return;
  preferences.previous = preferences.profiles;
  preferences.hasPrevious = true;
}
}  // namespace vw
