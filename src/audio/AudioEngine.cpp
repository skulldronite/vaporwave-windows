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
    m_epoch = 0;
    m_epochStart = 0;
    m_epochBase = 0;
    m_eofIdx = ~0ull;
    m_localEpoch = 0;
    m_consumed = 0;
    m_base = m_carry = 0;
    m_tail = -1;
    m_localEnded = m_tempoActive = m_primeStretch = false;
    m_pauseGain = 0;
    m_hasTrack = false;
    m_playing = false;
    m_loading = false;
    m_trackEnded = false;
    m_loadFailed = false;
    m_posSec = 0;
    m_durationSec = 0;
    m_underruns = 0;
    m_outputFrames = 0;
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
        if (ma_device_init(nullptr, &cfg, &m->device) != MA_SUCCESS) {
            Log("audio: could not open the default output device");
            return false;
        }
        m->deviceInit = true;
        m_rate = m->device.sampleRate;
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
        float* sp[2] = {c.data(), c.data()};
        int const L = m->stretch.outputSeekLength(1.1f);
        if (L > 0 && std::cmp_less_equal(L, c.size())) m->stretch.outputSeek(sp, L);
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

    if ((!headless) && (ma_device_start(&m->device) != MA_SUCCESS)) {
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
        ma_device_uninit(&m->device);
        m->deviceInit = false;
    }
    m_quit = true;
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
}

// -------------------------------------------------------------------------------------------------
// Transport
// -------------------------------------------------------------------------------------------------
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

// -------------------------------------------------------------------------------------------------
// Parameters
// -------------------------------------------------------------------------------------------------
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
