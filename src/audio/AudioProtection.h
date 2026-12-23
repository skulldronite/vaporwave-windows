// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/TruePeak.h"

#include <array>
#include <cstdint>
#include <vector>

namespace vw {
enum class ProtectionKind : uint8_t { Off, Peak };
struct ProtectionPreset {
  float speed = 1, pitch = 1;
};
struct ProtectionSettings {
  ProtectionKind kind = ProtectionKind::Peak;
  // Normal, Slowed, Mellow, Rush, Nightcore, Custom. EQ uses Custom protection.
  uint32_t enabled = 0b111110;
  bool normalSafety = true;
  bool eqHeadroom = false;  // Internal reference path only; production uses limiter protection.
  std::array<ProtectionPreset, 4> presets{{{.speed = .85f, .pitch = .85f},
                                           {.speed = .9f, .pitch = .95f},
                                           {.speed = 1.2f, .pitch = 1.05f},
                                           {.speed = 1.25f, .pitch = 1.25f}}};
  [[nodiscard]] ProtectionKind resolve(float speed, float pitch, bool eq = false) const;
};

// A fixed lookahead delay keeps comparison switches aligned. Normal/Off is a pure
// delayed copy. All storage is prepared off the callback; process never allocates.
class AudioProtection {
 public:
  void prepare(uint32_t rate);
  void reset();
  [[nodiscard]] uint32_t latency() const { return m_delay; }
  [[nodiscard]] uint64_t engagedFrames() const { return m_engaged; }
  [[nodiscard]] float minimumGain() const { return m_minimumGain; }
  void process(float& left, float& right, ProtectionKind kind);

 private:
  struct Peak {
    uint64_t at = 0;
    float value = 0;
  };
  std::vector<std::array<float, 2>> m_audio;
  std::vector<Peak> m_peaks;
  std::vector<double> m_gains;
  TruePeakMeter m_meter;
  uint32_t m_window = 0;
  uint64_t m_engaged = 0;
  float m_minimumGain = 1;
  uint32_t m_delay = 0, m_audioAt = 0, m_gainAt = 0;
  uint64_t m_frame = 0, m_head = 0, m_tail = 0;
  double m_sum = 0, m_envelope = 1, m_release = 0;
  float m_peak = 0, m_step = 1;
  bool m_first = true;
};
}  // namespace vw
