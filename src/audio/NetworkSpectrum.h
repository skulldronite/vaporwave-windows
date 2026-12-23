// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
namespace vw {
// Resonance's fixed 256-range, 8192-sample analyser. Callback storage is preallocated.
class NetworkSpectrum {
 public:
  void init(float rate);
  void push(const float* mono, int count);
  void clear();
  uint64_t read(float* out, int count) const;

 private:
  struct Transform {
    void init(int size);
    void run(const float* samples);
    std::vector<float> real, imag, window, cosine, sine;
    std::vector<int> reverse;
  };
  void configureNetworkRanges();
  int analysisHop() const;
  void measureBands();
  void publish();
  float m_rate = 48000;
  int m_fill = 0;
  Transform m_fft;
  std::vector<float> m_ring;
  std::array<int, 256> m_first{}, m_end{};
  std::array<float, 256> m_tilt{}, m_values{};
  std::array<std::atomic<float>, 256> m_published{};
  std::atomic<uint64_t> m_revision{0};
};
}  // namespace vw
