// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/NetworkSpectrum.h"

#include <algorithm>
#include <cmath>

namespace vw {
// Network package 03C5DAF2...: archived 2026-12-13 00:48:08 analyser.
// Keep the 500 Hz offset, sequential bin reservation and actual-bin tilt intact.
void NetworkSpectrum::configureNetworkRanges() {
  float const hi = std::min(16000.0f, m_rate * 0.45f);
  float const binHz = m_rate / 8192;
  int const end = std::min(static_cast<int>(std::ceil(hi / binHz)), 4096);
  int previous = std::max(1, static_cast<int>(std::floor(40 / binHz)));
  for (int band = 0; band < 256; ++band) {
    float const edge = 540 * std::pow((hi + 500) / 540,
                                      static_cast<float>(band + 1) / 256) - 500;
    int const first = previous;
    int const last = std::clamp(static_cast<int>(std::round(edge / binHz)),
                                first + 1, end - (255 - band));
    auto const index = static_cast<size_t>(band);
    m_first[index] = first;
    m_end[index] = last;
    previous = last;
    float const f0 = static_cast<float>(first) * binHz;
    float const f1 = static_cast<float>(last) * binHz;
    m_tilt[index] = 3 * std::log2(std::sqrt(f0 * f1) / 1000);
  }
}
int NetworkSpectrum::analysisHop() const {
  return std::clamp(static_cast<int>(m_rate / 60), 128, 4096);
}
}  // namespace vw
