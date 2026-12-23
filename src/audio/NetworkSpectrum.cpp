// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/NetworkSpectrum.h"

#include <algorithm>
#include <cmath>
#include <cstring>
namespace vw {
void NetworkSpectrum::init(float rate) {
  m_rate = std::isfinite(rate) ? std::clamp(rate, 8000.0f, 384000.0f) : 48000;
  m_fft.init(8192);
  m_ring.assign(8192, 0);
  configureNetworkRanges();
  clear();
}
void NetworkSpectrum::clear() {
  m_fill = 0;
  m_values.fill(0);
  publish();
}
void NetworkSpectrum::publish() {
  m_revision.fetch_add(1, std::memory_order_acq_rel);
  for (size_t i = 0; i < m_values.size(); ++i)
    m_published[i].store(m_values[i], std::memory_order_relaxed);
  m_revision.fetch_add(1, std::memory_order_release);
}
uint64_t NetworkSpectrum::read(float* out, int count) const {
  if (out == nullptr || count <= 0) return 0;
  for (int attempt = 0; attempt < 3; ++attempt) {
    auto const before = m_revision.load(std::memory_order_acquire);
    if ((before & 1U) != 0) continue;
    for (int i = 0; i < count; ++i)
      out[i] = i < 256 ? m_published[static_cast<size_t>(i)].load(std::memory_order_relaxed) : 0;
    std::atomic_thread_fence(std::memory_order_acquire);
    if (before == m_revision.load(std::memory_order_acquire)) return before;
  }
  std::fill(out, out + count, 0.0f);
  return 0;
}
void NetworkSpectrum::push(const float* mono, int count) {
  int const hop = analysisHop();
  for (int i = 0; i < count; ++i) {
    m_ring[static_cast<size_t>(m_fill++)] = mono[i];
    if (m_fill == 8192) {
      measureBands();
      int const retained = 8192 - hop;
      std::memmove(m_ring.data(), m_ring.data() + hop,
                   static_cast<size_t>(retained) * sizeof(float));
      m_fill = retained;
    }
  }
}
void NetworkSpectrum::measureBands() {
  m_fft.run(m_ring.data());
  float const release = std::exp(-static_cast<float>(analysisHop()) / (m_rate * 40 / 1000));
  for (int i = 0; i < 256; ++i) {
    auto const band = static_cast<size_t>(i);
    float peak = 0;
    for (int bin = m_first[band]; bin < m_end[band]; ++bin) {
      auto const at = static_cast<size_t>(bin);
      float const power = m_fft.real[at] * m_fft.real[at] + m_fft.imag[at] * m_fft.imag[at];
      peak = std::max(peak, power);
    }
    float const amplitude = std::sqrt(peak) / (8192 * 0.25f);
    float const db = 20 * std::log10(amplitude + 1e-6f) + m_tilt[band];
    float const target = std::pow(std::clamp((db + 54) / 44, 0.0f, 1.0f), 1.7f);
    auto& value = m_values[band];
    value = target > value ? target : value * release + target * (1 - release);
  }
  publish();
}
}  // namespace vw
