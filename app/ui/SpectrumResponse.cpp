// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SpectrumResponse.h"

#include <algorithm>
#include <cmath>
namespace cr {
float SampleVisualizer(std::span<const float> values, float position) {
  if (values.empty()) return 0;
  if (values.size() == 1) return values.front();
  int const last = static_cast<int>(values.size()) - 1;
  position = std::clamp(position, 0.0f, static_cast<float>(last));
  int const left = std::min(static_cast<int>(position), last - 1), right = left + 1;
  float const t = position - static_cast<float>(left);
  return std::lerp(values[static_cast<size_t>(left)], values[static_cast<size_t>(right)],
                   t * t * (3 - 2 * t));
}
float VisualizerEnvelope(float previous, float target, float dt, const VisualizerTuning& tuning) {
  float const tau = (target > previous ? tuning.rise : tuning.fall) / 1000;
  if (tau <= 0) return target;
  return previous + (target - previous) * (1 - std::exp(-std::max(0.0f, dt) / tau));
}
float VisualizerBarHeight(float level, float viewportHeight, const VisualizerTuning& tuning) {
  return std::max(4.0f, (viewportHeight - 4) * (0.04f + 0.96f * std::pow(level, tuning.variation)) *
                            tuning.height / 100);
}
}  // namespace cr
