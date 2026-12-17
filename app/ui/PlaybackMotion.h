#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cr {
// Presentation only. Audio position remains the authority for transport and lyrics.
class PlaybackPosition {
 public:
  double sample(double actual, double duration, double speed, bool running, uint64_t track,
                uint64_t seek, double now) {
    actual = std::clamp(actual, 0.0, std::max(0.0, duration));
    if (!m_ready || track != m_track || seek != m_seek || running != m_running || now < m_time ||
        now - m_time > 250 || !running) {
      m_display = actual;
      m_changed = now;
    } else {
      double const dt = (now - m_time) / 1000;
      if (actual != m_actual) m_changed = now;
      // Advance between callback updates; slowly correct phase rather than stepping.
      double const predicted = m_display + dt * speed;
      double const correction = (actual - predicted) * (1 - std::exp(-dt / 0.25));
      m_display = std::max(m_display, predicted + correction);
      // A stalled device must not leave a fictitious clock running indefinitely.
      m_display = std::min(m_display, actual + 0.08 * speed);
      if (now - m_changed > 100) m_display = std::min(m_display, actual);
    }
    m_ready = true;
    m_track = track;
    m_seek = seek;
    m_running = running;
    m_time = now;
    m_actual = actual;
    return std::clamp(m_display, 0.0, std::max(0.0, duration));
  }

 private:
  bool m_ready = false, m_running = false;
  uint64_t m_track = 0, m_seek = 0;
  double m_display = 0, m_actual = 0, m_time = 0, m_changed = 0;
};
inline float PlaybackFxHeight(float level) {
  return 0.10f + 0.78f * std::pow(std::clamp(level, 0.0f, 1.0f), 1.5f);
}
}  // namespace cr
