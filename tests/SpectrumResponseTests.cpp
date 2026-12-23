// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "ui/NetworkVisualizer.h"
#include "ui/SpectrumResponse.h"

#include <algorithm>
#include <array>
#include <cmath>
namespace vw::tests {
namespace {
using namespace cr;
void AlternativeOriginalResponse() {
  std::array<float, 4> values{0.1f, 0.3f, 0.5f, 0.7f};
  for (int i = 0; i <= 300; ++i) {
    float const at = static_cast<float>(i) / 100;
    int const left = std::min(static_cast<int>(at), 2);
    float const t = at - static_cast<float>(left);
    Near(SampleVisualizer(values, at),
         std::lerp(values[static_cast<size_t>(left)], values[static_cast<size_t>(left) + 1],
                   t * t * (3 - 2 * t)),
         1e-6);
  }
  auto const tuning = VisualizerDefaults(VisualizerMode::Alternative);
  for (float const height : {120.0f, 232.0f, 700.0f}) {
    for (float const level : {0.0f, 0.1f, 0.5f, 1.0f})
      Near(VisualizerBarHeight(level, height, tuning),
           std::max(4.0f, (height - 4) * (0.04f + 0.96f * std::pow(level, 1.5f))), 1e-5);
  }
}
void SharedCalibrationAndTransition() {
  Check(VisualizerBarCount(1232, 1) == 64, "default user multiplier is internally0.83");
  Check(VisualizerBarCount(1600, 1) == 83, "wide PC gets83bars at same calibration");
  Check(VisualizerBarCount(1600, 2) == 166, "user multiplier scales calibrated baseline");
  Check(VisualizerBarCount(4000, 4) == 256 && VisualizerBarCount(100, 0.25f) == 16,
        "display limits remain bounded");
  LiveVisualizerMode() = VisualizerMode::Resonance;
  LiveVisualizerPreset() = vw::VisualizerFactory(VisualizerMode::Resonance);
  SetVisualizerExpansion(0);
  Near(RenderVisualizerTuning().fullness, 35, 1e-5);
  SetVisualizerExpansion(0.5f);
  auto const middle = RenderVisualizerTuning();
  Near(middle.fullness, 37.5, 1e-5);
  Near(middle.rise, 17.5, 1e-5);
  Near(middle.width, 1.5, 1e-5);
  SetVisualizerExpansion(1);
  Near(RenderVisualizerTuning().fullness, 40, 1e-5);
  std::array<float, 9> peak{};
  peak[4] = 1;
  float const narrow = NetworkBlendedLevel(peak, 2, 9, 25, 1);
  float const wide = NetworkBlendedLevel(peak, 2, 9, 25, 2);
  Near(NetworkBlendedLevel(peak, 2, 9, 25, 1.5), (narrow + wide) / 2, 1e-6);
  SetVisualizerExpansion(0);
}
void DirectionalTiming() {
  auto t = VisualizerDefaults(VisualizerMode::Resonance, true);
  float const rise = VisualizerEnvelope(0.2f, 0.8f, 0.016f, t);
  float const fall = VisualizerEnvelope(0.8f, 0.2f, 0.016f, t);
  t.fall = 250;
  Near(VisualizerEnvelope(0.2f, 0.8f, 0.016f, t), rise, 1e-6);
  Check(VisualizerEnvelope(0.8f, 0.2f, 0.016f, t) > fall, "fall only slows descent");
  t.rise = 250;
  Check(VisualizerEnvelope(0.2f, 0.8f, 0.016f, t) < rise, "rise controls upward response");
  t.rise = t.fall = 0;
  Near(VisualizerEnvelope(0.2f, 0.8f, 0.016f, t), 0.8, 1e-6);
}
}  // namespace
std::span<const Case> SpectrumResponseCases() {
  static const Case cases[] = {
      {.name = "alternative-original-response", .run = AlternativeOriginalResponse},
      {.name = "shared-calibration-and-transition", .run = SharedCalibrationAndTransition},
      {.name = "directional-timing", .run = DirectionalTiming}};
  return cases;
}
}  // namespace vw::tests
