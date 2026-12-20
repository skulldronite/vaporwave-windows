// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/NetworkSpectrum.h"
#include <atomic>
#include <cmath>
#include <vector>

namespace vw {

// RBJ peaking filter, direct form II transposed. State is kept when coefficients change, so moving
// a slider never clicks.
struct Biquad {
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  float z1 = 0, z2 = 0;
  void setPeaking(float freq, float q, float gainDb, float sampleRate);
  void process(float* x, int n) {
    for (int i = 0; i < n; ++i) {
      float const in = x[i];
      float const out = b0 * in + z1;
      z1 = b1 * in - a1 * out + z2;
      z2 = b2 * in - a2 * out;
      x[i] = out;
    }
  }
  void reset() { z1 = z2 = 0; }
};

// Mono FFT analyser feeding the visualiser: broad logarithmic peak bands, 0..1 each.
class SpectrumAnalyzer {
 public:
  static constexpr int kBands = 24;
  static constexpr int kFft = 1024;

  void init(float sampleRate);
  void push(const float* mono, int n, bool network = false);  // audio thread
  void read(float* out, int count) const;
  uint64_t readNetwork(float* out, int count) const;
  void decay(float amount);                // audio thread, when nothing is playing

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
  int m_fill = 0;
  std::atomic<float> m_bands[kBands];
  NetworkSpectrum m_network;
  bool m_networkActive = false;
};

}  // namespace vw
