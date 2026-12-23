// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/NetworkSpectrum.h"

#include <cmath>
#include <numbers>

namespace vw {
void NetworkSpectrum::Transform::init(int size) {
  real.resize(static_cast<size_t>(size));
  imag.resize(static_cast<size_t>(size));
  window.resize(static_cast<size_t>(size));
  reverse.resize(static_cast<size_t>(size));
  cosine.resize(static_cast<size_t>(size / 2));
  sine.resize(static_cast<size_t>(size / 2));
  unsigned int bits = 0;
  while ((1u << bits) < static_cast<unsigned int>(size))
    ++bits;
  for (int i = 0; i < size; ++i) {
    unsigned int reversed = 0;
    for (unsigned int bit = 0; bit < bits; ++bit)
      reversed |= ((static_cast<unsigned int>(i) >> bit) & 1u) << (bits - bit - 1);
    reverse[static_cast<size_t>(i)] = static_cast<int>(reversed);
    window[static_cast<size_t>(i)] =
        0.5f - 0.5f * std::cos(2 * std::numbers::pi_v<float> * static_cast<float>(i) /
                               static_cast<float>(size - 1));
  }
  for (int i = 0; i < size / 2; ++i) {
    float const angle =
        -2 * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(size);
    cosine[static_cast<size_t>(i)] = std::cos(angle);
    sine[static_cast<size_t>(i)] = std::sin(angle);
  }
}
void NetworkSpectrum::Transform::run(const float* samples) {
  int const size = static_cast<int>(real.size());
  for (int i = 0; i < size; ++i) {
    auto const from = static_cast<size_t>(i), to = static_cast<size_t>(reverse[from]);
    float const weight = window[from];
    real[to] = samples[from] * weight;
    imag[to] = 0;
  }
  for (int length = 2; length <= size; length *= 2) {
    int const half = length / 2, stride = size / length;
    for (int block = 0; block < size; block += length) {
      for (int offset = 0; offset < half; ++offset) {
        auto const a = static_cast<size_t>(block) + static_cast<size_t>(offset), b = a + half;
        auto const tw = static_cast<size_t>(offset) * static_cast<size_t>(stride);
        float const rotatedReal = real[b] * cosine[tw] - imag[b] * sine[tw];
        float const rotatedImag = real[b] * sine[tw] + imag[b] * cosine[tw];
        float const oldReal = real[a], oldImag = imag[a];
        real[a] = oldReal + rotatedReal;
        imag[a] = oldImag + rotatedImag;
        real[b] = oldReal - rotatedReal;
        imag[b] = oldImag - rotatedImag;
      }
    }
  }
}
}  // namespace vw
