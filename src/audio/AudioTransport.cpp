#include "audio/AudioEngine.h"
#include "audio/AudioEngineInternal.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>

namespace vw {
// Transport
void AudioEngine::load(const std::string& path, double hint, double startSec, bool autoplay) {
  if (path.empty()) {
    clear();
    return;
  }
  hint = std::isfinite(hint) ? std::max(0.0, hint) : 0.0;
  startSec = std::isfinite(startSec) ? std::max(0.0, startSec) : 0.0;
  if (hint > 0) startSec = std::min(startSec, hint);
  startSec = std::min(startSec, std::nextafter(0x1p64, 0.0) / m_rate);
  {
    std::scoped_lock const lk(m_cmdMutex);
    m_pending.hasLoad = true;
    m_pending.path = Widen(path);
    m_pending.hint = hint;
    m_pending.hasSeek = startSec > 0.01;
    m_pending.seekSec = startSec;
    m_posSec = startSec;
    m_durationSec = hint;
    m_hasTrack = true;
    m_loading = true;
    m_trackEnded = false;
    m_loadFailed = false;
    m_playing = autoplay;
    m_pending.serial = ++m_serial;
  }
  m_cv.notify_one();
}

void AudioEngine::clear() {
  {
    std::scoped_lock const lock(m_cmdMutex);
    m_pending = Pending{};
    m_pending.hasLoad = true;
    m_playing = false;
    m_hasTrack = false;
    m_loading = false;
    m_trackEnded = false;
    m_loadFailed = false;
    m_posSec = 0;
    m_durationSec = 0;
    m_pending.serial = ++m_serial;
  }
  m_cv.notify_one();
}

void AudioEngine::play() {
  if (m_hasTrack.load()) m_playing = true;
}
void AudioEngine::pause() {
  m_playing = false;
}
void AudioEngine::togglePlay() {
  if (m_playing.load())
    pause();
  else
    play();
}

void AudioEngine::seek(double sec) {
  if (!std::isfinite(sec) || !m_hasTrack) return;
  double const dur = m_durationSec.load();
  sec = std::max<double>(sec, 0);
  if (dur > 0 && sec > dur) sec = dur;
  sec = std::min(sec, std::nextafter(0x1p64, 0.0) / m_rate);
  {
    std::scoped_lock const lk(m_cmdMutex);
    m_pending.hasSeek = true;
    m_pending.seekSec = sec;
  }
  m_trackEnded = false;
  m_cv.notify_one();
}

// Parameters
void AudioEngine::setVolume(float v) {
  if (!std::isfinite(v)) return;
  m_volume = std::clamp(v, 0.0f, 1.0f);
}
void AudioEngine::setSpeed(float s) {
  if (!std::isfinite(s)) return;
  m_speed = std::clamp(s, 0.25f, 2.5f);
}
void AudioEngine::setPitch(float p) {
  if (!std::isfinite(p)) return;
  m_pitch = std::clamp(p, 0.5f, 2.0f);
}
void AudioEngine::setEqEnabled(bool on) {
  m_eqEnabled = on;
}
void AudioEngine::setEqGain(int band, float db) {
  if (!std::isfinite(db)) return;
  if (band < 0 || band >= kEqBands) return;
  m_eqGain[band] = std::clamp(db, -12.0f, 12.0f);
  ++m_eqVersion;
}
float AudioEngine::eqGain(int band) const {
  return (band >= 0 && band < kEqBands) ? m_eqGain[band].load() : 0.0f;
}
float AudioEngine::eqFrequency(int band) {
  static const float f[kEqBands] = {32, 64, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
  return (band >= 0 && band < kEqBands) ? f[band] : 1000.0f;
}
void AudioEngine::spectrum(float* out, int count) const {
  m->spectrum.read(out, count);
}

}  // namespace vw
