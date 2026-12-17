#include "audio/AudioEngineInternal.h"
#include "audio/Decoder.h"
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

float SoftClip(float x) {
  const float t = 0.9f;
  float const a = std::fabs(x);
  if (a <= t) return x;
  float const s = x < 0 ? -1.0f : 1.0f;
  return s * (t + (1.0f - t) * std::tanh((a - t) / (1.0f - t)));
}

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
  // Keep the established pipeline through unity to avoid dropping its buffered audio.
  // A new track or seek can safely restore the normal-speed bypass.
  bool const tempo = m_tempoActive || playbackSpeed != 1.0f || playbackPitch != 1.0f;
  if (tempo != m_tempoActive) {
    m_tempoActive = tempo;
    if (tempo) {
      impl.stretch.reset();
      m_primeStretch = true;
    }
  }
  if (tempo) impl.stretch.setTransposeFactor(playbackPitch);
  uint32_t need = n;
  if (tempo) {
    double const d = static_cast<double>(n) * playbackSpeed + m_carry;
    need = static_cast<uint32_t>(d);
    m_carry = d - need;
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
  if (m_primeStretch && tempo) {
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
  } else {
    std::memcpy(impl.outL.data(), impl.inL.data(), n * sizeof(float));
    std::memcpy(impl.outR.data(), impl.inR.data(), n * sizeof(float));
  }

  // 4. Equalizer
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

  // 5. Volume (smoothed), pause/resume fade, soft limiter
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
    float const l = SoftClip(impl.outL[i] * g);
    float const r = SoftClip(impl.outR[i] * g);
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
  m_posSec.store(m_base + static_cast<double>(m_consumed) / m_rate, std::memory_order_relaxed);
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
        m_tail = static_cast<int64_t>(impl.stretch.outputLatency()) + impl.stretch.inputLatency();
      m_tail -= n;
    } else {
      m_tail = 0;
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
