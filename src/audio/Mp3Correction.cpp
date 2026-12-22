// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/Mp3Correction.h"
#include "util/I18n.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace vw::export_detail {
void Mp3Correction::prepare(uint64_t frames, uint32_t rate) {
  m_rate = rate;
  // Bound the map even for corrupt duration metadata or unusually long recordings.
  if (frames / stride > 16'000'000) throw std::runtime_error(Tr("This MP3 export is too long."));
  m_gain.assign(static_cast<size_t>(frames / stride + 2), 1);
}
float Mp3Correction::gain(uint64_t frame) const {
  if (m_gain.empty()) return 1;
  size_t const at = static_cast<size_t>(frame / stride);
  if (at + 1 >= m_gain.size()) return m_gain.back();
  float const t = static_cast<float>(frame % stride) / stride;
  float const smooth = .5f - .5f * std::cos(std::numbers::pi_v<float> * t);
  return m_gain[at] + smooth * (m_gain[at + 1] - m_gain[at]);
}
bool Mp3Correction::add(const std::vector<float>& peaks) {
  bool changed = false;
  auto next = m_gain;
  int const hold = std::max(1, static_cast<int>(m_rate * .02 / stride));
  int const ramp = std::max(1, static_cast<int>(m_rate * .03 / stride));
  for (size_t i = 0; i < peaks.size(); ++i) {
    if (peaks[i] <= 1.0f) continue;
    changed = true;
    float const target = m_gain[i] * .995f / peaks[i];
    for (int d = -hold - ramp; d <= hold + ramp; ++d) {
      auto const at = static_cast<int64_t>(i) + d;
      if (at < 0 || static_cast<uint64_t>(at) >= next.size()) continue;
      float const t = static_cast<float>(std::max(0, std::abs(d) - hold)) / ramp;
      float const weight = .5f + .5f * std::cos(std::numbers::pi_v<float> * t);
      next[static_cast<size_t>(at)] = std::min(next[static_cast<size_t>(at)],
                                             1 - (1 - target) * weight);
    }
  }
  m_gain.swap(next);
  return changed;
}
float Mp3Correction::affectedFraction() const {
  if (m_gain.empty()) return 0;
  auto const count = std::count_if(m_gain.begin(), m_gain.end(), [](float g) { return g < .999f; });
  return static_cast<float>(count) / static_cast<float>(m_gain.size());
}
float Mp3Correction::minimumGain() const {
  return m_gain.empty() ? 1 : *std::min_element(m_gain.begin(), m_gain.end());
}
}  // namespace vw::export_detail
