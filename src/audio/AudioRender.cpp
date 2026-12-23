// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/AudioEngineInternal.h"
#include "audio/Decoder.h"
#include "audio/ProcessingFrames.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numbers>
#include <utility>

namespace vw {

namespace {
constexpr uint32_t kBlock = 1024;

}  // namespace

// Audio callback
void AudioEngine::render(float* out, uint32_t frames) {
  if (!m_initialised) {
    std::memset(out, 0, static_cast<size_t>(frames) * 2 * sizeof(float));
    return;
  }
  uint32_t done = 0;
  while (done < frames) {
    bool const changing = m_speedRamp.moving() || m_pitchRamp.moving() ||
                          m_speed.load(std::memory_order_relaxed) != m_speedRamp.target ||
                          m_pitch.load(std::memory_order_relaxed) != m_pitchRamp.target;
    uint32_t const n = std::min(frames - done, changing ? uint32_t{128} : kBlock);
    renderBlock(out + static_cast<size_t>(done) * 2, n);
    done += n;
  }
}

void AudioEngine::renderBlock(float* out, uint32_t n) {
  Impl& impl = *m;

  // 1. A seek / new track happened: drop whatever stale audio is queued.
  AudioEpoch epoch;
  uint64_t const requestedSeek = m_seekIssued.load();
  if (!m_epoch.tryRead(epoch) || epoch.serial != m_serial.load() ||
      (epoch.seekId < requestedSeek && m_seekApplied.load() < requestedSeek)) {
    std::memset(out, 0, static_cast<size_t>(n) * 2 * sizeof(float));
    return;
  }
  if (epoch.generation != m_localEpoch) {
    m_localEpoch = epoch.generation;
    m_ring.setReadPos(epoch.start);
    m_consumed = 0;
    m_base = epoch.base;
    m_carry = 0;
    m_tail = -1;
    m_localEnded = false;
    m_tempoActive = false;
    impl.stretch.reset();
    impl.protection.reset();
    impl.finalSafety.reset();
    impl.unityBlend = 0;
    m_primeStretch = true;
    m_posSec.store(m_base, std::memory_order_relaxed);
    markSeekApplied(epoch.seekId);
  }

  bool const wantPlay =
      m_playing.load(std::memory_order_relaxed) && !m_loading && !m_localEnded && m_localEpoch != 0;
  const float rampStep = 1.0f / (0.010f * static_cast<float>(m_rate));

  if (!wantPlay && m_pauseGain <= 0.0f) {
    m_speedRamp.reset(m_speed.load(std::memory_order_relaxed));
    m_pitchRamp.reset(m_pitch.load(std::memory_order_relaxed));
    std::memset(out, 0, static_cast<size_t>(n) * 2 * sizeof(float));
    impl.spectrum.decay(0.92f);
    return;
  }

  // 2. How much source audio does this block consume?
  float const playbackSpeed =
      m_speedRamp.advance(m_speed.load(std::memory_order_relaxed), n, m_rate);
  float const playbackPitch =
      m_pitchRamp.advance(m_pitch.load(std::memory_order_relaxed), n, m_rate);
  bool const requestedTempo = playbackSpeed != 1.0f || playbackPitch != 1.0f;
  if (requestedTempo && !m_tempoActive) {
    impl.stretch.reset();
    m_primeStretch = true;
    m_tempoActive = true;
  }
  if (requestedTempo)
    impl.unityBlend = 0;
  else if (m_tempoActive && (impl.unityBlend == 0u))
    impl.unityBlend = std::max(1u, m_rate / 100);
  bool const tempo = m_tempoActive;
  if (tempo) impl.stretch.setTransposeFactor(playbackPitch);
  double const carryBefore = m_carry;
  uint32_t need = n;
  if (tempo) {
    need = static_cast<uint32_t>(ProcessingFrames(n, playbackSpeed, m_carry));
  } else {
    m_carry = 0;
  }

  uint64_t const eofIdx = epoch.eof;
  bool const atEof = eofIdx != ~0ull;
  size_t availableFrames = m_ring.readable();
  if (atEof) {
    uint64_t const remainingFrames = eofIdx > m_ring.readPos() ? eofIdx - m_ring.readPos() : 0;
    availableFrames = static_cast<size_t>(std::min<uint64_t>(availableFrames, remainingFrames));
  }
  if (!atEof && m_consumed == 0 && availableFrames < need) {
    m_carry = carryBefore;
    std::memset(out, 0, static_cast<size_t>(n) * 2 * sizeof(float));
    return;
  }
  if (m_primeStretch && tempo) {
    int const prime = impl.stretch.outputSeekLength(playbackSpeed);
    if (!atEof && prime > 0 && std::cmp_less_equal(prime, impl.seekL.size()) &&
        availableFrames < static_cast<size_t>(prime) + need) {
      // A newly opened decoder may not have filled the ring yet. Preserve the
      // source clock and pre-roll request instead of priming with missing audio.
      m_carry = carryBefore;
      std::memset(out, 0, static_cast<size_t>(n) * 2 * sizeof(float));
      return;
    }
    // switching the stretcher on (or after a seek): feed it the start of the audio as pre-roll so
    // its output begins at once instead of after its latency of silence
    m_primeStretch = false;
    int const L = impl.stretch.outputSeekLength(playbackSpeed);
    if (L > 0 && std::cmp_less_equal(L, impl.seekL.size()) &&
        availableFrames >= static_cast<size_t>(L) + need) {
      m_ring.read(impl.tmp.data(), static_cast<size_t>(L));
      for (int i = 0; i < L; ++i) {
        impl.seekL[static_cast<size_t>(i)] = impl.tmp[static_cast<size_t>(i) * 2];
        impl.seekR[static_cast<size_t>(i)] = impl.tmp[static_cast<size_t>(i) * 2 + 1];
      }
      float* sp[2] = {impl.seekL.data(), impl.seekR.data()};
      impl.stretch.outputSeek(sp, L);
      m_consumed += static_cast<uint64_t>(L);
      availableFrames -= static_cast<size_t>(L);
    }
  }
  if (!tempo) m_primeStretch = false;
  uint32_t toRead = 0;
  if (wantPlay || m_pauseGain > 0.0f)
    toRead = static_cast<uint32_t>(std::min<size_t>(need, availableFrames));

  // Pausing fades out over the ramp instead of cutting: keep consuming while the gain is still > 0.
  m_ring.read(impl.tmp.data(), toRead);
  for (uint32_t i = 0; i < toRead; ++i) {
    impl.inL[i] = impl.tmp[static_cast<size_t>(i) * 2];
    impl.inR[i] = impl.tmp[static_cast<size_t>(i) * 2 + 1];
  }
  for (uint32_t i = toRead; i < need; ++i) {
    impl.inL[i] = 0;
    impl.inR[i] = 0;
  }
  if (toRead < need && !atEof && m_consumed > 0 && wantPlay)
    m_underruns.fetch_add(1, std::memory_order_relaxed);

  m_consumed += toRead;

  bool const exhausted = atEof && m_ring.readPos() >= eofIdx;

  // 3. Time-stretch / pitch-shift. Untouched normal playback bypasses the stretcher.
  if (tempo) {
    float* ip[2] = {impl.inL.data(), impl.inR.data()};
    float* op[2] = {impl.outL.data(), impl.outR.data()};
    impl.stretch.process(ip, static_cast<int>(need), op, static_cast<int>(n));
    if (impl.unityBlend != 0u) {
      float const length = static_cast<float>(std::max(1u, m_rate / 100));
      for (uint32_t i = 0; i < n; ++i) {
        float const blend = 1 - static_cast<float>(impl.unityBlend) / length;
        impl.outL[i] += blend * (impl.inL[i] - impl.outL[i]);
        impl.outR[i] += blend * (impl.inR[i] - impl.outR[i]);
        if (impl.unityBlend != 0u) --impl.unityBlend;
      }
      if (impl.unityBlend == 0u) m_tempoActive = false;
    }
  } else {
    std::memcpy(impl.outL.data(), impl.inL.data(), n * sizeof(float));
    std::memcpy(impl.outR.data(), impl.inR.data(), n * sizeof(float));
  }

  // 4. Equalizer. Headroom is calculated on the control thread from the combined
  // response. Smooth changes preserve the chosen EQ shape; protection catches transients.
  float const headroomTarget = m_eqEnabled.load() && m_autoHeadroom.load()
                                   ? m_eqHeadroomGain.load(std::memory_order_acquire)
                                   : 1;
  float const headroomK = 1 - std::exp(-1.0f / (.005f * static_cast<float>(m_rate)));
  for (uint32_t i = 0; i < n; ++i) {
    impl.eqHeadroom += (headroomTarget - impl.eqHeadroom) * headroomK;
    impl.outL[i] *= impl.eqHeadroom;
    impl.outR[i] *= impl.eqHeadroom;
  }
  if (m_eqEnabled.load(std::memory_order_relaxed)) {
    uint32_t const v = m_eqVersion.load(std::memory_order_relaxed);
    if (v != m_eqSeen) {
      m_eqSeen = v;
      for (int b = 0; b < kEqBands; ++b) {
        float const g = m_eqGain[b].load(std::memory_order_relaxed);
        m_eqActive[static_cast<size_t>(b)] = std::fabs(g) >= 0.05f;
        for (auto& c : impl.eq)
          c[b].setPeaking(eqFrequency(b), std::numbers::sqrt2_v<float>, g,
                          static_cast<float>(m_rate));
      }
    }
    for (int b = 0; b < kEqBands; ++b) {
      if (!m_eqActive[static_cast<size_t>(b)]) continue;
      impl.eq[0][b].process(impl.outL.data(), static_cast<int>(n));
      impl.eq[1][b].process(impl.outR.data(), static_cast<int>(n));
    }
  }

  bool const activeEq = m_eqEnabled.load(std::memory_order_relaxed) &&
                        std::ranges::any_of(m_eqActive, [](bool active) { return active; });
  float const targetSpeed = m_speed.load(std::memory_order_relaxed);
  float const targetPitch = m_pitch.load(std::memory_order_relaxed);
  // A return to Normal still contains processed audio until the ramp/crossfade ends.
  bool const returningToNormal = tempo && targetSpeed == 1 && targetPitch == 1;
  auto const settings = protectionSettings();
  auto const protection = settings.resolve(targetSpeed, targetPitch, activeEq || returningToNormal);
  bool const normal = targetSpeed == 1 && targetPitch == 1 && !activeEq && !tempo;
  auto const finalKind =
      normal && settings.normalSafety ? ProtectionKind::Peak : ProtectionKind::Off;
  uint64_t const engagedBefore = impl.protection.engagedFrames() + impl.finalSafety.engagedFrames();
  // 5. Shared processed protection before volume; Normal safety only after volume.
  float const vol = m_volume.load(std::memory_order_relaxed);
  float const targetGain = wantPlay ? 1.0f : 0.0f;
  float const volK = 1.0f - std::exp(-1.0f / (0.015f * static_cast<float>(m_rate)));
  for (uint32_t i = 0; i < n; ++i) {
    m_volSmoothed += (vol - m_volSmoothed) * volK;
    if (m_pauseGain < targetGain)
      m_pauseGain = std::min(targetGain, m_pauseGain + rampStep);
    else if (m_pauseGain > targetGain)
      m_pauseGain = std::max(targetGain, m_pauseGain - rampStep);
    float const g = m_volSmoothed * m_volSmoothed * m_pauseGain;
    float l = impl.outL[i], r = impl.outR[i];
    impl.protection.process(l, r, protection);
    l *= g;
    r *= g;
    impl.finalSafety.process(l, r, finalKind);
    out[static_cast<size_t>(i) * 2] = l;
    out[static_cast<size_t>(i) * 2 + 1] = r;
    impl.mono[i] = (l + r) * 0.5f;
  }
  // A command can arrive during DSP work. Discard this obsolete block before
  // publishing its position, spectrum, delivered duration or end notification.
  if (epoch.serial != m_serial.load() || requestedSeek != m_seekIssued.load()) {
    std::memset(out, 0, static_cast<size_t>(n) * 2 * sizeof(float));
    return;
  }
  m_protectionFrames.fetch_add(
      impl.protection.engagedFrames() + impl.finalSafety.engagedFrames() - engagedBefore,
      std::memory_order_relaxed);
  m_posSec.store(m_base + std::max(0.0, static_cast<double>(m_consumed) / m_rate -
                                            static_cast<double>(impl.protection.latency() +
                                                                impl.finalSafety.latency()) *
                                                playbackSpeed / m_rate),
                 std::memory_order_relaxed);
  auto const now = SteadyMs();
  if (now - m_spectrumReadMs.load(std::memory_order_relaxed) < 500) {
    impl.spectrum.push(impl.mono.data(), static_cast<int>(n),
                       m_networkRequested.load(std::memory_order_acquire) &&
                           now - m_networkReadMs.load(std::memory_order_relaxed) < 500);
  } else
    impl.spectrum.decay(0.85f);
  if (wantPlay) {
    uint64_t const delivered = need == 0 ? n : (uint64_t{toRead} * n) / need;
    m_outputFrames.fetch_add(delivered, std::memory_order_relaxed);
  }

  // 7. End of track: let the stretcher's pipeline flush, then flag it for the UI thread.
  if (exhausted && !m_localEnded) {
    if (tempo) {
      if (m_tail < 0)
        m_tail = static_cast<int64_t>(impl.stretch.outputLatency()) + impl.stretch.inputLatency() +
                 (impl.protection.latency() + impl.finalSafety.latency());
      m_tail -= n;
    } else {
      if (m_tail < 0)
        m_tail = std::max<int64_t>(
            0, static_cast<int64_t>(impl.protection.latency() + impl.finalSafety.latency()) -
                   (n - toRead));
      else
        m_tail -= n;
    }
    if (m_tail <= 0) {
      m_localEnded = true;
      m_endedSerial.store(epoch.serial);
      m_endedSeekId.store(requestedSeek);
      m_trackEnded.store(true);
      m_posSec.store(m_durationSec.load());
    }
  }
}

}  // namespace vw
