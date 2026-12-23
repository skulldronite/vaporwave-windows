// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/EqHeadroom.h"

#include "audio/AudioEngine.h"
#include "audio/Dsp.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace vw {
float EqHeadroomGain(const std::array<float, 10>& gains, uint32_t rate) {
  std::array<Biquad, 10> filters{};
  for (int i = 0; i < 10; ++i)
    filters[static_cast<size_t>(i)].setPeaking(
        AudioEngine::eqFrequency(i), std::numbers::sqrt2_v<float>, gains[static_cast<size_t>(i)],
        static_cast<float>(rate));
  double maximum = 1;
  for (int i = 0; i <= 4096; ++i) {
    double const frequency = 10 * std::pow(static_cast<double>(rate) / 20, i / 4096.0);
    auto const z = std::polar(1.0, -2 * std::numbers::pi * frequency / rate);
    double response = 1;
    for (size_t band = 0; band < filters.size(); ++band) {
      if (std::abs(gains[band]) < .05f) continue;
      auto const& b = filters[band];
      response *=
          std::abs((static_cast<double>(b.b0) + static_cast<double>(b.b1) * z +
                    static_cast<double>(b.b2) * z * z) /
                   (1.0 + static_cast<double>(b.a1) * z + static_cast<double>(b.a2) * z * z));
    }
    maximum = std::max(maximum, response);
  }
  return static_cast<float>(1 / maximum);
}
}  // namespace vw
