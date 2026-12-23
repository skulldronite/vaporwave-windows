// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <array>

namespace vw {
enum class VisualizerProfile : uint8_t { Resonance, Alternative };
struct VisualizerView {
  float height = 100, variation = 1.5f, rise = 30, fall = 110;
  float flutter = 0, fullness = 0, blend = 0, width = 0;
  bool operator==(const VisualizerView&) const = default;
};
struct VisualizerPreset {
  std::array<VisualizerView, 2> views;  // preview, expanded
  float bars = 1;  // user-facing multiplier; calibrated baseline is 0.83 internally
  bool operator==(const VisualizerPreset&) const = default;
};
VisualizerPreset VisualizerFactory(VisualizerProfile profile);
struct VisualizerPreferences {
  VisualizerPreferences();
  bool enabled = false, edited = false, hasPrevious = false;
  VisualizerProfile selected = VisualizerProfile::Resonance;
  std::array<VisualizerPreset, 2> profiles, previous;
};
bool VisualizerDiffers(const VisualizerPreset& a, const VisualizerPreset& b,
                       VisualizerProfile profile);
void CloseVisualizerSession(VisualizerPreferences& preferences);
}  // namespace vw
