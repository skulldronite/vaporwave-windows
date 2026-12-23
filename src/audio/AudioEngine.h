// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/AudioEpoch.h"
#include "audio/AudioProtection.h"
#include "audio/RingBuffer.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace vw {

// Real-time playback engine.
//
//   decoder thread:  file -> IDecoder -> RingBuffer          (does all disk/codec work, may block)
//   callback: ring -> stretch -> EQ/headroom -> processed protection -> volume -> Normal guard
//                    (never locks,
//                    never allocates, never calls back into the UI: it only sets flags)
//   UI thread:       calls load/play/seek/set* and polls position()/consumeTrackEnded()
class AudioEngine {
 public:
  static constexpr int kEqBands = 10;

  AudioEngine();
  ~AudioEngine();
  AudioEngine(const AudioEngine&) = delete;
  AudioEngine& operator=(const AudioEngine&) = delete;
  AudioEngine(AudioEngine&&) = delete;
  AudioEngine& operator=(AudioEngine&&) = delete;

  // headless = no audio device: the caller pulls audio with render() (tests, offline checks).
  bool init(bool headless = false, uint32_t headlessRate = 48000);
  void shutdown();

  // transport (UI thread)
  void load(const std::string& path, double hint, double startSec, bool autoplay);
  void clear();  // discard the current decoder and buffered audio without reporting a load failure
  bool decoderReleased() const { return m_releasedSerial.load() == m_serial.load(); }
  void play();
  void pause();
  void togglePlay();
  void seek(double sec);
  bool playing() const { return m_playing.load() && !endedForCurrent(); }
  bool hasTrack() const { return m_hasTrack.load(); }
  bool loading() const { return m_loading.load(); }
  // A paused, opened source has enough current-epoch PCM for a handoff.
  bool readyToPlay() const {
    AudioEpoch epoch;
    if (loading() || !hasTrack() || seeking() || !m_epoch.tryRead(epoch) ||
        epoch.serial != m_serial.load())
      return false;
    auto const queued = m_ring.writePos() - epoch.start;
    // Processed playback also needs the stretcher's pre-roll plus a callback block.
    auto const needed = speed() == 1 && pitch() == 1 ? m_rate / 10 : 36864u;
    return queued >= needed || (epoch.eof != ~0ull && queued > 0);
  }
  // While a seek is pending this reports its target, so the UI never sees the old
  // position again between the click and the jump.
  double position() const {
    bool const seekPending = m_hasTrack.load() && m_seekIssued.load(std::memory_order_acquire) >
                                                      m_seekApplied.load(std::memory_order_acquire);
    return seekPending ? m_seekTarget.load() : m_posSec.load();
  }
  uint64_t seekRevision() const { return m_seekIssued.load(std::memory_order_acquire); }
  bool seeking() const {
    return m_hasTrack.load() && seekRevision() > m_seekApplied.load(std::memory_order_acquire);
  }
  double duration() const { return m_durationSec.load(); }
  // True once per finished track / failed load (polled by the UI, which then advances the queue).
  bool consumeTrackEnded();
  bool consumeLoadFailed() { return m_loadFailed.exchange(false); }

  // sound shaping
  void setVolume(float v);  // 0..1
  float volume() const { return m_volume.load(); }
  void setSpeed(float s);  // tempo, 0.25..2.5 (pitch unchanged)
  void setPitch(float p);  // pitch multiplier, 0.5..2.0 (tempo unchanged)
  float speed() const { return m_speed.load(); }
  float pitch() const { return m_pitch.load(); }
  void setProtectionSettings(const ProtectionSettings& settings);
  ProtectionSettings protectionSettings() const;
  void setEqEnabled(bool on);
  bool eqEnabled() const { return m_eqEnabled.load(); }
  void setEqGain(int band, float db);  // -12..+12
  float eqGain(int band) const;
  static float eqFrequency(int band);

  // Visualiser bands (0..1), any thread.
  void spectrum(float* out, int count) const;
  void playbackSpectrum(float* out, int count) const;  // read-only mode, shared FFT
  uint64_t networkSpectrum(float* out, int count) const;

  // diagnostics
  uint32_t sampleRate() const { return m_rate; }
  uint64_t underruns() const { return m_underruns.load(); }
  uint64_t protectionFrames() const { return m_protectionFrames.load(); }
  float eqHeadroomGain() const { return m_eqHeadroomGain.load(); }
  // Delivered music duration since init, excluding pauses, loading and underrun silence.
  double renderedSeconds() const { return static_cast<double>(m_outputFrames.load()) / m_rate; }

  // Audio callback body; public so headless callers can pull audio.
  void render(float* out, uint32_t frames);

 private:
  // Owned exclusively by the audio callback; public getters continue reporting chosen targets.
  struct ParameterRamp {
    float current = 1, target = 1, start = 1;
    uint32_t elapsed = 0, duration = 0;
    void reset(float value);
    float advance(float value, uint32_t frames, uint32_t rate);
    [[nodiscard]] bool moving() const { return elapsed < duration; }
  };
  struct Impl;
  struct Pending {
    bool hasLoad = false, hasSeek = false;
    std::wstring path;
    double hint = 0, seekSec = 0;
    uint64_t serial = 0;
    uint64_t seekId = 0;  // which seek() call asked for seekSec (0 = a load's resume position)
  };
  std::atomic<uint64_t> m_releasedSerial{0};  // acknowledged only after the decoder closes its file

  void decoderLoop();
  void renderBlock(float* out, uint32_t n);
  void updateEqHeadroom();
  void startEpoch(double baseSec, uint64_t seekId, uint64_t serial);
  void finishEpoch(uint64_t end);
  void markSeekApplied(uint64_t id);
  bool endedForCurrent() const;

  std::unique_ptr<Impl> m;
  std::atomic<ProtectionKind> m_protectionKind{ProtectionKind::Peak};
  std::atomic<uint32_t> m_protectionEnabled{0b111110};
  std::atomic<bool> m_normalSafety{true}, m_autoHeadroom{true};
  std::atomic<float> m_eqHeadroomGain{1};
  std::atomic<uint64_t> m_protectionFrames{0};
  std::array<std::atomic<uint64_t>, 4> m_protectionPresets{};
  RingBuffer m_ring;
  uint32_t m_rate = 48000;
  std::atomic<bool> m_initialised{false};

  // producer -> consumer hand-off for discontinuities (load / seek)
  AudioEpochMailbox m_epoch;
  AudioEpoch m_decoderEpoch;  // decoder-only, including the EOF boundary for this generation

  // consumer-only state (audio thread)
  uint64_t m_localEpoch = 0;
  uint64_t m_consumed = 0;
  double m_base = 0, m_carry = 0;
  int64_t m_tail = -1;
  bool m_localEnded = false;
  bool m_tempoActive = false;
  bool m_primeStretch = false;  // the stretcher was just switched on / jumped: pre-roll it so the
                                // sound continues without a gap
  ParameterRamp m_speedRamp, m_pitchRamp;
  float m_pauseGain = 0, m_volSmoothed = 0;
  uint32_t m_eqSeen = 0;
  std::array<bool, kEqBands> m_eqActive{};

  // shared state
  std::atomic<bool> m_playing{false}, m_hasTrack{false}, m_loading{false}, m_trackEnded{false},
      m_loadFailed{false};
  std::atomic<double> m_posSec{0}, m_durationSec{0};
  std::atomic<uint64_t> m_endedSerial{0}, m_endedSeekId{0};
  // seek() calls made / seen by the audio callback, and where the latest one points
  std::atomic<uint64_t> m_seekIssued{0}, m_seekApplied{0};
  std::atomic<double> m_seekTarget{0};
  std::atomic<float> m_volume{0.85f}, m_speed{1.0f}, m_pitch{1.0f};
  std::atomic<bool> m_eqEnabled{false};
  std::atomic<float> m_eqGain[kEqBands];
  std::atomic<uint32_t> m_eqVersion{1};
  std::atomic<uint64_t> m_serial{0}, m_underruns{0};
  std::atomic<uint64_t> m_outputFrames{0};
  // When the UI last read the spectrum (steady clock, ms). The short-window peak analysis
  // runs only while somebody is looking.
  mutable std::atomic<int64_t> m_spectrumReadMs{0}, m_networkReadMs{0};
  mutable std::atomic<bool> m_networkRequested{false};
  static int64_t SteadyMs();

  // decoder thread plumbing
  std::thread m_thread;
  std::mutex m_cmdMutex;
  std::condition_variable m_cv;
  Pending m_pending;
  std::atomic<bool> m_quit{false};
};

}  // namespace vw
