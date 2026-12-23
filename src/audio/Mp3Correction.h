// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
#include <vector>

namespace vw::export_detail {
// A small gain map (one node per 128 PCM frames), independent of callback size.
// Both channels share the same smooth envelope. Untouched regions remain at 1.
class Mp3Correction {
 public:
  static constexpr uint32_t stride = 128;
  void prepare(uint64_t frames, uint32_t rate);
  [[nodiscard]] float gain(uint64_t frame) const;
  bool add(const std::vector<float>& peaks);
  [[nodiscard]] float affectedFraction() const;
  [[nodiscard]] float minimumGain() const;

 private:
  uint32_t m_rate = 0;
  std::vector<float> m_gain;
};
}  // namespace vw::export_detail
