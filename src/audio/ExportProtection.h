// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/ExportAudio.h"

namespace vw::export_detail {
// Offline adapter uses the same sample processor as AudioEngine, compensating
// its fixed latency without dropping the last frames or padding the saved copy.
class ProtectedSink {
 public:
  ProtectedSink(const ExportOptions& options, const ExportSink& sink)
      : m_normal(options.speed == 1 && options.pitch == 1 && options.protection.normalSafety
                     ? ProtectionKind::Peak
                     : ProtectionKind::Off),
        m_kind(options.protection.resolve(options.speed, options.pitch)),
        m_skip(prepare(ExportSampleRate(options))),
        m_sink(&sink) {
    m_buffer.reserve(4096);
  }
  void push(std::span<const float> stereo) {
    m_buffer.clear();
    for (size_t i = 0; i < stereo.size(); i += 2)
      frame(stereo[i], stereo[i + 1]);
    if (!m_buffer.empty()) (*m_sink)(m_buffer);
  }
  void finish() {
    m_buffer.clear();
    for (uint32_t i = 0; i < m_processor.latency() + m_final.latency(); ++i)
      frame(0, 0);
    if (!m_buffer.empty()) (*m_sink)(m_buffer);
  }

 private:
  // Readies both processors and returns the delay they add, which the output skips.
  uint32_t prepare(uint32_t rate) {
    m_processor.prepare(rate);
    m_final.prepare(rate);
    return m_processor.latency() + m_final.latency();
  }
  void frame(float left, float right) {
    m_processor.process(left, right, m_kind);
    m_final.process(left, right, m_normal);
    if (m_skip != 0u) {
      --m_skip;
      return;
    }
    m_buffer.push_back(left);
    m_buffer.push_back(right);
  }
  AudioProtection m_processor, m_final;
  ProtectionKind m_normal = ProtectionKind::Off;
  ProtectionKind m_kind = ProtectionKind::Off;
  uint32_t m_skip = 0;
  const ExportSink* m_sink;
  std::vector<float> m_buffer;
};
}  // namespace vw::export_detail
