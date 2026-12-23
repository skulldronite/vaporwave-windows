// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace vw {
// Eight-times, 64-tap windowed-sinc estimate. This is an estimate of reconstructed
// peaks, not a promise about every possible DAC filter. No callback allocations.
class TruePeakMeter {
 public:
  static constexpr uint32_t taps = 64, delay = taps / 2;
  TruePeakMeter();
  void reset();
  float process(float left, float right, bool measure = true);

 private:
  std::array<std::array<double, taps>, 7> m_coefficients{};
  // Mirrored rings keep the FIR inner loop contiguous, without per-tap modulo.
  std::array<float, static_cast<size_t>(taps * 2)> m_left{}, m_right{};
  uint32_t m_at = 0;
};
}  // namespace vw
