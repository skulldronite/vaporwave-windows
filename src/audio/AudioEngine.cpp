// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/AudioEngine.h"

#include "audio/AudioEngineInternal.h"
#include "audio/Decoder.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <utility>

namespace vw {

namespace {
constexpr uint32_t kBlock = 1024;                 // frames processed per inner block
constexpr size_t kRingFrames = size_t{1} << 17u;  // ~2.7 s at 48 kHz
}  // namespace

namespace {

void NotificationCallback(const ma_device_notification* n) {
  switch (n->type) {
    case ma_device_notification_type_started:
      Log("audio device started");
      break;
    case ma_device_notification_type_stopped:
      Log("audio device stopped");
      break;
    case ma_device_notification_type_rerouted:
      Log("audio device re-routed (default output changed)");
      break;
    case ma_device_notification_type_interruption_began:
      Log("audio interruption began");
      break;
    case ma_device_notification_type_interruption_ended:
      Log("audio interruption ended");
      break;
    default:
      break;
  }
}

}  // namespace

AudioEngine::AudioEngine() : m(std::make_unique<Impl>()) {
  setProtectionSettings({});
  for (auto& g : m_eqGain)
    g.store(0.0f);
}

AudioEngine::~AudioEngine() {
  shutdown();
}

bool AudioEngine::init(bool headless, uint32_t headlessRate) {
  if (m_initialised) return true;
  if (headless && (headlessRate < 8000 || headlessRate > 384000)) return false;
  m_ring.init(kRingFrames);
  m_pending = Pending{};
  m_decoderEpoch = {};
  m_epoch.publish(m_decoderEpoch);
  m_seekIssued = 0;
  m_seekApplied = 0;
  m_seekTarget = 0;
  m_localEpoch = 0;
  m_consumed = 0;
  m_base = m_carry = 0;
  m_tail = -1;
  m_localEnded = m_tempoActive = m_primeStretch = false;
  m_speedRamp.reset(m_speed.load());
  m_pitchRamp.reset(m_pitch.load());
  m_pauseGain = 0;
  m_hasTrack = false;
  m_playing = false;
  m_loading = false;
  m_trackEnded = false;
  m_endedSerial = 0;
  m_endedSeekId = 0;
  m_loadFailed = false;
  m_posSec = 0;
  m_durationSec = 0;
  m_underruns = 0;
  m_outputFrames = 0;
  m_spectrumReadMs = m_networkReadMs = 0;
  m_networkRequested = false;
  for (auto& channel : m->eq)
    for (auto& filter : channel)
      filter.reset();

  if (headless) {
    m_rate = headlessRate;
  } else {
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = 0;  // the device's native rate: no extra OS-level resampling
    cfg.dataCallback = [](ma_device* device, void* output, const void*, ma_uint32 frameCount) {
      static_cast<AudioEngine*>(device->pUserData)->render(static_cast<float*>(output), frameCount);
    };
    cfg.notificationCallback = NotificationCallback;
    cfg.pUserData = this;
    cfg.periodSizeInMilliseconds = 20;
    cfg.performanceProfile = ma_performance_profile_conservative;
    if (ma_device_init(nullptr, &cfg, m->device.get()) != MA_SUCCESS) {
      Log("audio: could not open the default output device");
      return false;
    }
    m->deviceInit = true;
    m_rate = m->device->sampleRate;
  }

  m->inL.assign(8192, 0);
  m->inR.assign(8192, 0);
  m->outL.assign(kBlock, 0);
  m->outR.assign(kBlock, 0);
  m->tmp.assign(size_t{32768} * 2, 0);
  m->mono.assign(kBlock, 0);
  m->seekL.assign(32768, 0);
  m->seekR.assign(32768, 0);

  m->stretch.presetDefault(2, static_cast<float>(m_rate), true);
  m->protection.prepare(m_rate);
  m->finalSafety.prepare(m_rate);
  updateEqHeadroom();
  m->unityBlend = 0;
  // Warm the stretcher up on noise so any lazy allocation happens now, not on the audio thread.
  {
    std::vector<float> a(4096), b(4096);
    uint32_t seed = 12345;
    for (auto& v : a) {
      seed = seed * 1664525u + 1013904223u;
      v = (static_cast<float>(std::bit_cast<int32_t>(seed)) / 2147483648.0f) * 0.2f;
    }
    float* ip[2] = {a.data(), a.data()};
    float* op[2] = {b.data(), b.data()};
    m->stretch.setTransposeFactor(1.1f);
    for (int i = 0; i < 4; ++i)
      m->stretch.process(ip, 3000, op, 2400);
    // and the pre-roll path (it allocates on first use)
    std::vector<float> c(32768, 0.0f);
    for (auto& v : c) {
      seed = seed * 1664525u + 1013904223u;
      v = (static_cast<float>(std::bit_cast<int32_t>(seed)) / 2147483648.0f) * 0.2f;
    }
    int const L = m->stretch.outputSeekLength(1.1f);
    if (L > 0 && std::cmp_less_equal(L, c.size())) {
      float* sp[2] = {c.data(), c.data()};
      m->stretch.outputSeek(sp, L);
    }
    m->stretch.reset();
  }
  m->spectrum.init(static_cast<float>(m_rate));
  m_eqSeen = 0;
  m_volSmoothed = m_volume.load();

  m_initialised = true;
  m_quit = false;
  try {
    m_thread = std::thread([this] {
      try {
        decoderLoop();
      } catch (std::exception const& error) {
        Log("audio decoder stopped: {}", error.what());
        std::scoped_lock const lock(m_cmdMutex);
        m_playing = false;
        m_hasTrack = false;
        m_loadFailed = true;
        m_posSec = 0;
        m_durationSec = 0;
        m_loading = false;
      }
    });
  } catch (...) {
    shutdown();
    throw;
  }

  if ((!headless) && (ma_device_start(m->device.get()) != MA_SUCCESS)) {
    Log("audio: could not start the output device");
    shutdown();
    return false;
  }

  Log("audio engine ready: {} Hz{}", m_rate, headless ? " (headless)" : "");
  return true;
}

void AudioEngine::shutdown() {
  if (!m_initialised) return;
  m_initialised = false;
  if (m->deviceInit) {
    ma_device_uninit(m->device.get());
    m->deviceInit = false;
  }
  m_quit = true;
  m_cv.notify_all();
  if (m_thread.joinable()) m_thread.join();
}

}  // namespace vw
