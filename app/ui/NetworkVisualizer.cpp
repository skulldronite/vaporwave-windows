// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/NetworkVisualizer.h"

#include <algorithm>
#include <cmath>

namespace cr {
float NetworkPooledLevel(std::span<const float> measured, int bar, int bars) {
  if (measured.empty() || bars <= 0 || bar < 0 || bar >= bars) return 0;
  int const count = static_cast<int>(measured.size());
  int const visible = std::min(bars, count);
  if (bar >= visible) return 0;
  int const first = bar * count / visible, last = (bar + 1) * count / visible;
  float peak = 0;
  for (int i = first; i < last; ++i)
    peak = std::max(peak, measured[static_cast<size_t>(i)]);
  return peak;
}
float NetworkShoulderLevel(std::span<const float> measured, int bar, int bars, float blend,
                           int width) {
  float const own = NetworkPooledLevel(measured, bar, bars);
  if (blend <= 0 || width <= 0 || bar < 0 || bar >= bars) return own;
  int const radius = std::clamp(width, 1, 8);
  float lifted = own;
  for (int distance = 1; distance <= radius; ++distance) {
    float const fade = static_cast<float>(radius + 1 - distance) / static_cast<float>(radius);
    float const weight = std::clamp(blend / 100 * fade, 0.0f, 1.0f);
    for (int const neighbour : {bar - distance, bar + distance}) {
      if (neighbour < 0 || neighbour >= bars) continue;
      float const source = NetworkPooledLevel(measured, neighbour, bars);
      lifted = std::max(lifted, own + (source - own) * weight);
    }
  }
  return lifted;  // Read original peaks only: no cascading, no loss of strong notes.
}
float NetworkBlendedLevel(std::span<const float> measured, int bar, int bars, float blend,
                          float width) {
  float const radius = std::clamp(width, 0.0f, 8.0f);
  int const low = static_cast<int>(std::floor(radius)), high = static_cast<int>(std::ceil(radius));
  float const a = NetworkShoulderLevel(measured, bar, bars, blend, low);
  if (low == high) return a;
  return std::lerp(a, NetworkShoulderLevel(measured, bar, bars, blend, high),
                   radius - static_cast<float>(low));
}
float NetworkFlutter(float previous, float target, float dt, float reduction) {
  if (reduction <= 0) return target;  // exact bypass at factory setting
  float const amount = std::clamp(reduction / 100, 0.0f, 1.0f);
  // Smooth small changes over time, never across frequencies. Large attacks bypass the
  // additional filter; intermediate changes progressively regain the original response.
  float const difference = std::abs(target - previous);
  float const transient = std::clamp((difference - 0.025f) / 0.095f, 0.0f, 1.0f);
  float const tau = 0.140f * amount * (1 - transient);
  if (tau <= 0.00001f || target == 0) return target;
  return previous + (target - previous) * (1 - std::exp(-std::max(0.0f, dt) / tau));
}
float NetworkHeight(float level, float viewportHeight, float fullness) {
  float const x = std::clamp(level, 0.0f, 1.0f);
  float const strength = 3 * std::clamp(fullness / 100, 0.0f, 1.0f);
  // Bounded lift: zero and one are fixed, with diminishing lift near the ceiling.
  float const body = strength == 0 ? x : x * (1 + strength) / (1 + strength * x);
  return std::max(4.0f, (viewportHeight - 4) * (0.04f + 0.96f * body));
}
}  // namespace cr
