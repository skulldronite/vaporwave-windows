// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/TruePeak.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace vw {
TruePeakMeter::TruePeakMeter() {
  constexpr double pi = std::numbers::pi;
  for (size_t phase = 0; phase < m_coefficients.size(); ++phase) {
    double sum = 0;
    for (uint32_t i = 0; i < taps; ++i) {
      double const x = static_cast<double>(i) - delay + static_cast<double>(phase + 1) / 8.0;
      double const window = std::abs(x) >= delay ? 0
                                                 : .42 + .5 * std::cos(pi * x / delay) +
                                                       .08 * std::cos(2 * pi * x / delay);
      double const coefficient = std::abs(x) < 1e-12 ? 1 : std::sin(pi * x) / (pi * x);
      m_coefficients[phase][taps - 1 - i] = coefficient * window;
      sum += coefficient * window;
    }
    std::ranges::transform(m_coefficients[phase], m_coefficients[phase].begin(),
                           [sum](auto coefficient) { return coefficient / sum; });
  }
}
void TruePeakMeter::reset() {
  m_left = {};
  m_right = {};
  m_at = 0;
}
float TruePeakMeter::process(float left, float right, bool measure) {
  m_left[m_at] = m_left[m_at + taps] = left;
  m_right[m_at] = m_right[m_at + taps] = right;
  float peak = std::max(std::abs(left), std::abs(right));
  for (auto const& coefficients : m_coefficients) {
    if (!measure) break;
    double l = 0, r = 0;
    for (uint32_t i = 0; i < taps; ++i) {
      l += coefficients[i] * m_left[m_at + 1 + i];
      r += coefficients[i] * m_right[m_at + 1 + i];
    }
    peak = std::max(peak, static_cast<float>(std::max(std::abs(l), std::abs(r))));
  }
  m_at = (m_at + 1) % taps;
  return peak;
}
}  // namespace vw
