#include "audio/Dsp.h"

#include <algorithm>
#include <cstring>

namespace vw {

static const float kPi = 3.14159265358979323846f;

void Biquad::setPeaking(float freq, float q, float gainDb, float sampleRate) {
    if (sampleRate <= 0) sampleRate = 44100;
    freq = std::min(freq, sampleRate * 0.45f);
    float A = std::pow(10.0f, gainDb / 40.0f);
    float w0 = 2.0f * kPi * freq / sampleRate;
    float alpha = std::sin(w0) / (2.0f * q);
    float cs = std::cos(w0);
    float a0 = 1.0f + alpha / A;
    b0 = (1.0f + alpha * A) / a0;
    b1 = (-2.0f * cs) / a0;
    b2 = (1.0f - alpha * A) / a0;
    a1 = (-2.0f * cs) / a0;
    a2 = (1.0f - alpha / A) / a0;
}

// ---------------------------------------------------------------------------------------------
void SpectrumAnalyzer::init(float sampleRate) {
    m_rate = sampleRate;
    m_window.resize(kFft);
    for (int i = 0; i < kFft; ++i)
        m_window[(size_t)i] = 0.5f - 0.5f * std::cos(2.0f * kPi * i / (kFft - 1));
    m_ring.assign(kFft, 0.0f);
    m_work.assign(kFft, {});
    m_tw.resize(kFft / 2);
    for (int i = 0; i < kFft / 2; ++i)
        m_tw[(size_t)i] = std::polar(1.0f, -2.0f * kPi * i / kFft);
    m_bitrev.resize(kFft);
    int bits = 0;
    while ((1 << bits) < kFft)
        ++bits;
    for (int i = 0; i < kFft; ++i) {
        int r = 0;
        for (int b = 0; b < bits; ++b)
            if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        m_bitrev[(size_t)i] = r;
    }
    // Log spaced bands from 40 Hz to 16 kHz.
    float lo = 40.0f, hi = std::min(16000.0f, sampleRate * 0.45f);
    m_bandLo.resize(kBands);
    m_bandHi.resize(kBands);
    m_bandTilt.resize(kBands);
    float binHz = sampleRate / kFft;
    for (int b = 0; b < kBands; ++b) {
        float f0 = lo * std::pow(hi / lo, (float)b / kBands);
        float f1 = lo * std::pow(hi / lo, (float)(b + 1) / kBands);
        int i0 = std::max(1, (int)std::floor(f0 / binHz));
        int i1 = std::max(i0 + 1, (int)std::ceil(f1 / binHz));
        m_bandLo[(size_t)b] = i0;
        m_bandHi[(size_t)b] = std::min(i1, kFft / 2);
        // Music has a roughly -3 dB/octave spectrum; tilt it so the highs are visible too.
        m_bandTilt[(size_t)b] = 3.0f * std::log2(std::sqrt(f0 * f1) / 1000.0f);
    }
    for (auto& a : m_bands)
        a.store(0.0f);
    m_fill = 0;
}

void SpectrumAnalyzer::push(const float* mono, int n) {
    for (int i = 0; i < n; ++i) {
        m_ring[(size_t)m_fill++] = mono[i];
        if (m_fill >= kFft) {
            compute();
            // 50% overlap
            std::memmove(m_ring.data(), m_ring.data() + kFft / 2, (kFft / 2) * sizeof(float));
            m_fill = kFft / 2;
        }
    }
}

void SpectrumAnalyzer::compute() {
    for (int i = 0; i < kFft; ++i)
        m_work[(size_t)m_bitrev[(size_t)i]] = {m_ring[(size_t)i] * m_window[(size_t)i], 0.0f};
    for (int len = 2; len <= kFft; len <<= 1) {
        int half = len / 2, step = kFft / len;
        for (int s = 0; s < kFft; s += len)
            for (int k = 0; k < half; ++k) {
                std::complex<float> t = m_work[(size_t)(s + k + half)] * m_tw[(size_t)(k * step)];
                std::complex<float> u = m_work[(size_t)(s + k)];
                m_work[(size_t)(s + k)] = u + t;
                m_work[(size_t)(s + k + half)] = u - t;
            }
    }
    for (int b = 0; b < kBands; ++b) {
        float peak = 0;
        for (int k = m_bandLo[(size_t)b]; k < m_bandHi[(size_t)b]; ++k)
            peak = std::max(peak, std::abs(m_work[(size_t)k]));
        float mag = peak / (kFft * 0.25f);  // 1.0 ~ full scale sine
        float db = 20.0f * std::log10(mag + 1e-6f) + m_bandTilt[(size_t)b];
        // Narrower window plus a gentle curve so loud, compressed tracks still show peaks and valleys.
        float level = std::pow(std::clamp((db + 54.0f) / 44.0f, 0.0f, 1.0f), 1.7f);
        float prev = m_bands[b].load(std::memory_order_relaxed);
        m_bands[b].store(level > prev ? level : prev * 0.80f + level * 0.20f, std::memory_order_relaxed);
    }
}

void SpectrumAnalyzer::read(float* out, int count) const {
    for (int i = 0; i < count; ++i) {
        int b = std::min(kBands - 1, (int)((float)i * kBands / std::max(1, count)));
        out[i] = m_bands[b].load(std::memory_order_relaxed);
    }
}

void SpectrumAnalyzer::decay(float amount) {
    for (auto& a : m_bands)
        a.store(a.load(std::memory_order_relaxed) * amount, std::memory_order_relaxed);
}

}  // namespace vw
