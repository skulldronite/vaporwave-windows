// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <atomic>
#include <vector>
namespace vw::tests {
class ArchivedNetworkSpectrum {
 public:
  static constexpr int kBands = 256;
  static constexpr int kFft = 8192;
  void init(float sampleRate);
  void push(const float* mono, int n);  // audio thread
  // Any thread. Smaller displays pool disjoint bands; outputs beyond kBands are zero.
  void read(float* out, int count) const;
  void decay(float amount);  // audio thread, when nothing is playing
 private:
  void compute();
  float m_rate = 44100;
  std::vector<float> m_window, m_ring;
  // The FFT works on separate real and imaginary arrays: std::complex multiplication is much
  // slower than plain arithmetic (it checks for infinities and NaNs on every product).
  std::vector<float> m_twRe, m_twIm, m_re, m_im;
  std::vector<int> m_bitrev;
  std::vector<int> m_bandLo, m_bandHi;
  std::vector<float> m_bandTilt;
  int m_fill = 0, m_hop = 800;
  std::atomic<float> m_bands[kBands];
};
}  // namespace vw::tests
