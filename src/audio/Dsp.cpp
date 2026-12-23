// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/Dsp.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <numbers>

namespace vw {

namespace {
constexpr float kPi = std::numbers::pi_v<float>;
}  // namespace

void Biquad::setPeaking(float freq, float q, float gainDb, float sampleRate) {
  if (sampleRate <= 0) sampleRate = 44100;
  freq = std::min(freq, sampleRate * 0.45f);
  float const A = std::pow(10.0f, gainDb / 40.0f);
  float const w0 = 2.0f * kPi * freq / sampleRate;
  float const alpha = std::sin(w0) / (2.0f * q);
  float const cs = std::cos(w0);
  float const a0 = 1.0f + alpha / A;
  b0 = (1.0f + alpha * A) / a0;
  b1 = (-2.0f * cs) / a0;
  b2 = (1.0f - alpha * A) / a0;
  a1 = (-2.0f * cs) / a0;
  a2 = (1.0f - alpha / A) / a0;
}

void SpectrumAnalyzer::init(float sampleRate) {
  m_rate = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.0f, 384000.0f) : 44100;
  m_window.resize(kFft);
  for (int i = 0; i < kFft; ++i)
    m_window[static_cast<size_t>(i)] =
        0.5f - 0.5f * std::cos(2.0f * kPi * static_cast<float>(i) / (kFft - 1));
  m_ring.assign(kFft, 0.0f);
  m_re.assign(kFft, 0.0f);
  m_im.assign(kFft, 0.0f);
  m_twRe.resize(kFft / 2);
  m_twIm.resize(kFft / 2);
  for (int i = 0; i < kFft / 2; ++i) {
    float const angle = -2.0f * kPi * static_cast<float>(i) / kFft;
    m_twRe[static_cast<size_t>(i)] = std::cos(angle);
    m_twIm[static_cast<size_t>(i)] = std::sin(angle);
  }
  m_bitrev.resize(kFft);
  unsigned int bits = 0;
  while ((1u << bits) < kFft)
    ++bits;
  for (unsigned int i = 0; i < kFft; ++i) {
    unsigned int r = 0;
    for (unsigned int b = 0; b < bits; ++b)
      if ((i & (1u << b)) != 0) r |= 1u << (bits - 1u - b);
    m_bitrev[i] = static_cast<int>(r);
  }
  // Log spaced bands from 40 Hz to 16 kHz.
  const float lo = 40.0f, hi = std::min(16000.0f, m_rate * 0.45f);
  m_bandLo.resize(kBands);
  m_bandHi.resize(kBands);
  m_bandTilt.resize(kBands);
  float const binHz = m_rate / kFft;
  for (int b = 0; b < kBands; ++b) {
    float const f0 = lo * std::pow(hi / lo, static_cast<float>(b) / kBands);
    float const f1 = lo * std::pow(hi / lo, static_cast<float>(b + 1) / kBands);
    int const i0 = std::max(1, static_cast<int>(std::floor(f0 / binHz)));
    int const i1 = std::max(i0 + 1, static_cast<int>(std::ceil(f1 / binHz)));
    m_bandLo[static_cast<size_t>(b)] = i0;
    m_bandHi[static_cast<size_t>(b)] = std::min(i1, kFft / 2);
    // Music has a roughly -3 dB/octave spectrum; tilt it so the highs are visible too.
    m_bandTilt[static_cast<size_t>(b)] = 3.0f * std::log2(std::sqrt(f0 * f1) / 1000.0f);
  }
  for (auto& a : m_bands)
    a.store(0.0f);
  m_network.init(m_rate);
  m_fill = 0;
}

void SpectrumAnalyzer::push(const float* mono, int n, bool network) {
  if (network)
    m_network.push(mono, n);
  else if (m_networkActive)
    m_network.clear();
  m_networkActive = network;
  for (int i = 0; i < n; ++i) {
    m_ring[static_cast<size_t>(m_fill++)] = mono[i];
    if (m_fill >= kFft) {
      compute();
      // 50% overlap
      std::memmove(m_ring.data(), m_ring.data() + kFft / 2, (kFft / 2) * sizeof(float));
      m_fill = kFft / 2;
    }
  }
}

void SpectrumAnalyzer::compute() {
  float* const re = m_re.data();
  float* const im = m_im.data();
  for (int i = 0; i < kFft; ++i) {
    auto const to = static_cast<size_t>(m_bitrev[static_cast<size_t>(i)]);
    re[to] = m_ring[static_cast<size_t>(i)] * m_window[static_cast<size_t>(i)];
    im[to] = 0.0f;
  }
  for (int len = 2; len <= kFft; len *= 2) {
    const int half = len / 2, step = kFft / len;
    for (int s = 0; s < kFft; s += len)
      for (int k = 0; k < half; ++k) {
        auto const lo = static_cast<size_t>(s) + static_cast<size_t>(k),
                   hi = static_cast<size_t>(s) + static_cast<size_t>(k) + static_cast<size_t>(half);
        auto const w = static_cast<size_t>(k) * static_cast<size_t>(step);
        float const tr = re[hi] * m_twRe[w] - im[hi] * m_twIm[w];
        float const ti = re[hi] * m_twIm[w] + im[hi] * m_twRe[w];
        float const ur = re[lo], ui = im[lo];
        re[lo] = ur + tr;
        im[lo] = ui + ti;
        re[hi] = ur - tr;
        im[hi] = ui - ti;
      }
  }
  for (int b = 0; b < kBands; ++b) {
    float peakSquared = 0;
    for (int k = m_bandLo[static_cast<size_t>(b)]; k < m_bandHi[static_cast<size_t>(b)]; ++k) {
      auto const bin = static_cast<size_t>(k);
      peakSquared = std::max(peakSquared, re[bin] * re[bin] + im[bin] * im[bin]);
    }
    float const peak = std::sqrt(peakSquared);  // one square root per band, not one per bin
    float const mag = peak / (kFft * 0.25f);    // 1.0 ~ full scale sine
    float const db = 20.0f * std::log10(mag + 1e-6f) + m_bandTilt[static_cast<size_t>(b)];
    // Narrower window plus a gentle curve so loud, compressed tracks still show peaks and valleys.
    float const level = std::pow(std::clamp((db + 54.0f) / 44.0f, 0.0f, 1.0f), 1.7f);
    float const prev = m_bands[b].load(std::memory_order_relaxed);
    float const release = std::exp(-(static_cast<float>(kFft) / 2) / (m_rate * 0.040f));
    m_bands[b].store(level > prev ? level : prev * release + level * (1.0f - release),
                     std::memory_order_relaxed);
  }
}

void SpectrumAnalyzer::read(float* out, int count) const {
  if (out == nullptr || count <= 0) return;
  int const visible = std::min(count, kBands);
  for (int i = 0; i < visible; ++i) {
    int const first = i * kBands / visible;
    int const last = (i + 1) * kBands / visible;
    float peak = 0;
    for (int b = first; b < last; ++b)
      peak = std::max(peak, m_bands[b].load(std::memory_order_relaxed));
    out[i] = peak;
  }
  std::fill(out + visible, out + count, 0.0f);
}

void SpectrumAnalyzer::decay(float amount) {
  for (auto& a : m_bands)
    a.store(a.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);
  if (m_networkActive) m_network.clear();
  m_networkActive = false;
}

uint64_t SpectrumAnalyzer::readNetwork(float* out, int count) const {
  return m_network.read(out, count);
}
}  // namespace vw
