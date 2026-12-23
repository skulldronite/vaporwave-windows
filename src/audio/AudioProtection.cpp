// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/AudioProtection.h"

#include <algorithm>
#include <cmath>

namespace vw {
ProtectionKind ProtectionSettings::resolve(float speed, float pitch, bool eq) const {
  int mode = 5;
  if (!eq && speed == 1 && pitch == 1)
    mode = 0;
  else if (!eq) {
    auto const match = std::ranges::find_if(presets, [&](auto const& preset) {
      return std::abs(speed - preset.speed) < .01f && std::abs(pitch - preset.pitch) < .01f;
    });
    if (match != presets.end()) mode = static_cast<int>(match - presets.begin()) + 1;
  }
  return ((enabled & (uint32_t{1} << static_cast<uint32_t>(mode))) != 0u) ? kind
                                                                          : ProtectionKind::Off;
}
namespace {
float Move(float from, float to, float step) {
  return from < to ? std::min(to, from + step) : std::max(to, from - step);
}
constexpr float kCeiling = 1.0f;
}  // namespace
void AudioProtection::prepare(uint32_t rate) {
  uint32_t const attack = std::max(uint32_t{1}, rate / 200);
  m_delay = attack + TruePeakMeter::taps;
  m_window = attack + TruePeakMeter::taps * 2;
  m_audio.resize(m_delay);
  m_peaks.resize(m_window + 2);
  m_gains.resize(attack + 1);
  m_release = std::exp(-1.0 / (.05 * rate));
  m_step = 1.0f / std::max(1.0f, .01f * static_cast<float>(rate));
  reset();
}
void AudioProtection::reset() {
  std::ranges::fill(m_audio, std::array<float, 2>{});
  std::ranges::fill(m_gains, 1.0);
  m_sum = static_cast<double>(m_gains.size());
  m_envelope = 1;
  m_audioAt = m_gainAt = 0;
  m_frame = m_head = m_tail = 0;
  m_first = true;
  m_meter.reset();
  m_engaged = 0;
  m_minimumGain = 1;
}
void AudioProtection::process(float& left, float& right, ProtectionKind kind) {
  float const peak = m_meter.process(left, right, kind == ProtectionKind::Peak || m_peak > 0);
  auto const size = m_peaks.size();
  while (m_head < m_tail && m_peaks[m_head % size].at + m_window < m_frame)
    ++m_head;
  while (m_head < m_tail && m_peaks[(m_tail - 1) % size].value <= peak)
    --m_tail;
  m_peaks[m_tail++ % size] = {.at = m_frame++, .value = peak};
  double const maximum = m_peaks[m_head % size].value;
  // Extra margin applies only around an actual over. Safe passages retain unity.
  double const target = maximum > kCeiling ? .99 / maximum : 1;
  m_envelope = std::min(target, 1 - (1 - m_envelope) * m_release);
  // Average the last attack-window gains. The larger peak window and audio
  // delay also cover the reconstruction filter's history on both sides.
  m_sum += m_envelope - m_gains[m_gainAt];
  m_gains[m_gainAt] = m_envelope;
  m_gainAt = (m_gainAt + 1) % static_cast<uint32_t>(m_gains.size());
  auto const delayed = m_audio[m_audioAt];
  m_audio[m_audioAt] = {left, right};
  m_audioAt = (m_audioAt + 1) % m_delay;
  left = delayed[0];
  right = delayed[1];
  double const outPeak = std::max(std::abs(left), std::abs(right));
  double const gain = std::clamp(std::min(m_sum / static_cast<double>(m_gains.size()),
                                          outPeak > kCeiling ? kCeiling / outPeak : 1.0),
                                 0.0, 1.0);
  float const limited = kind == ProtectionKind::Peak ? 1.0f : 0;
  if (m_first) {
    m_peak = limited;
    m_first = false;
  }
  m_peak = Move(m_peak, limited, m_step);
  auto const apply = [&](float x) {
    float result = x;
    if (m_peak > 0) result += m_peak * (static_cast<float>(x * gain) - x);
    return result;
  };
  left = apply(left);
  right = apply(right);
  if (kind == ProtectionKind::Peak && gain < .99999) {
    ++m_engaged;
    m_minimumGain = std::min(m_minimumGain, static_cast<float>(gain));
  }
  // During activation, guarantee safety as well as at the settled setting.
  float const resultPeak = std::max(std::abs(left), std::abs(right));
  if (kind == ProtectionKind::Peak && resultPeak > kCeiling) {
    float const correction = kCeiling / resultPeak;
    left *= correction;
    right *= correction;
  }
}
}  // namespace vw
