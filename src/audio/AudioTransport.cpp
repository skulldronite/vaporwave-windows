// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/AudioEngine.h"
#include "audio/AudioEngineInternal.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <numeric>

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
    m_pending.seekId = m_seekIssued.load();
    m_posSec = startSec;
    m_durationSec = hint;
    m_hasTrack = true;
    m_loading = true;
    m_trackEnded = false;
    m_loadFailed = false;
    m_playing = autoplay;
    m_pending.serial = ++m_serial;
    m_seekApplied = m_seekIssued.load();  // a load replaces any seek still on its way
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
    m_seekApplied = m_seekIssued.load();
    m_pending.seekId = m_seekIssued.load();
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
    m_pending.serial = m_serial.load();
    m_seekTarget = sec;
    m_trackEnded = false;
    m_pending.seekId = ++m_seekIssued;
  }
  m_cv.notify_one();
}

void AudioEngine::markSeekApplied(uint64_t id) {
  uint64_t current = m_seekApplied.load();
  while (current < id && !m_seekApplied.compare_exchange_weak(current, id)) {}
}

bool AudioEngine::endedForCurrent() const {
  return m_trackEnded.load() && m_endedSerial.load() == m_serial.load() &&
         m_endedSeekId.load() == m_seekIssued.load();
}

bool AudioEngine::consumeTrackEnded() {
  if (!endedForCurrent()) return false;
  if (!m_trackEnded.exchange(false)) return false;
  // Transport commands and this acknowledgement are UI-thread operations. An
  // old callback must not stop a newer seek/load by writing m_playing itself.
  m_playing = false;
  return true;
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
  updateEqHeadroom();
  ++m_eqVersion;
}
float AudioEngine::eqGain(int band) const {
  return (band >= 0 && band < kEqBands) ? m_eqGain[band].load() : 0.0f;
}
float AudioEngine::eqFrequency(int band) {
  static const float f[kEqBands] = {32, 64, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
  return (band >= 0 && band < kEqBands) ? f[band] : 1000.0f;
}
int64_t AudioEngine::SteadyMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
void AudioEngine::spectrum(float* out, int count) const {
  m_spectrumReadMs.store(SteadyMs(), std::memory_order_relaxed);
  m_networkRequested.store(false, std::memory_order_release);
  m->spectrum.read(out, count);
}
void AudioEngine::playbackSpectrum(float* out, int count) const {
  m_spectrumReadMs.store(SteadyMs(), std::memory_order_relaxed);
  if (out == nullptr || count <= 0) return;
  std::array<float, 24> bands{};
  m->spectrum.read(bands.data(), static_cast<int>(bands.size()));
  int const groups = std::min(count, static_cast<int>(bands.size()));
  for (int group = 0; group < groups; ++group) {
    int const first = group * static_cast<int>(bands.size()) / groups;
    int const end = (group + 1) * static_cast<int>(bands.size()) / groups;
    float const energy =
        std::accumulate(bands.begin() + first, bands.begin() + end, 0.0f,
                        [](float sum, float level) { return sum + (level * level); });
    out[group] = std::sqrt(energy / static_cast<float>(end - first));
  }
  std::fill(out + groups, out + count, 0.0f);
}
uint64_t AudioEngine::networkSpectrum(float* out, int count) const {
  m_networkReadMs.store(SteadyMs(), std::memory_order_relaxed);
  m_spectrumReadMs.store(SteadyMs(), std::memory_order_relaxed);
  m_networkRequested.store(true, std::memory_order_release);
  return m->spectrum.readNetwork(out, count);
}
}  // namespace vw
