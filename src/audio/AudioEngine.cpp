#include "audio/AudioEngine.h"

#include "audio/Decoder.h"
#include "audio/Dsp.h"
#include "miniaudio.h"
#include "signalsmith-stretch.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace vw {

namespace {
constexpr uint32_t kBlock = 1024;         // frames processed per inner block
constexpr size_t kChunk = 4096;           // frames decoded per read
constexpr size_t kRingFrames = 1u << 17;  // ~2.7 s at 48 kHz
}  // namespace

struct AudioEngine::Impl {
    ma_device device{};
    bool deviceInit = false;

    signalsmith::stretch::SignalsmithStretch<float> stretch;
    Biquad eq[2][kEqBands];
    SpectrumAnalyzer spectrum;

    std::vector<float> inL, inR, outL, outR, tmp, mono, seekL, seekR;
};

static inline float SoftClip(float x) {
    const float t = 0.9f;
    float a = std::fabs(x);
    if (a <= t) return x;
    float s = x < 0 ? -1.0f : 1.0f;
    return s * (t + (1.0f - t) * std::tanh((a - t) / (1.0f - t)));
}

static void DataCallback(ma_device* dev, void* out, const void*, ma_uint32 frames) {
    static_cast<AudioEngine*>(dev->pUserData)->render(static_cast<float*>(out), frames);
}

static void NotificationCallback(const ma_device_notification* n) {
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

AudioEngine::AudioEngine() : m(std::make_unique<Impl>()) {
    for (auto& g : m_eqGain)
        g.store(0.0f);
}

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init(bool headless, uint32_t headlessRate) {
    if (m_initialised) return true;
    m_ring.init(kRingFrames);

    if (headless) {
        m_rate = headlessRate;
    } else {
        ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = 2;
        cfg.sampleRate = 0;  // the device's native rate: no extra OS-level resampling
        cfg.dataCallback = DataCallback;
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
    m->tmp.assign(32768 * 2, 0);
    m->mono.assign(kBlock, 0);
    m->seekL.assign(32768, 0);
    m->seekR.assign(32768, 0);

    m->stretch.presetDefault(2, (float)m_rate, true);
    // Warm the stretcher up on noise so any lazy allocation happens now, not on the audio thread.
    {
        std::vector<float> a(4096), b(4096);
        uint32_t seed = 12345;
        for (auto& v : a) {
            seed = seed * 1664525u + 1013904223u;
            v = ((int32_t)seed / 2147483648.0f) * 0.2f;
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
            v = ((int32_t)seed / 2147483648.0f) * 0.2f;
        }
        float* sp[2] = {c.data(), c.data()};
        int L = m->stretch.outputSeekLength(1.1f);
        if (L > 0 && L <= (int)c.size()) m->stretch.outputSeek(sp, L);
        m->stretch.reset();
    }
    m->spectrum.init((float)m_rate);
    m_eqSeen = 0;
    m_volSmoothed = m_volume.load();

    m_initialised = true;
    m_quit = false;
    m_thread = std::thread([this] { decoderLoop(); });

    if (!headless) {
        if (ma_device_start(&m->device) != MA_SUCCESS) {
            Log("audio: could not start the output device");
            shutdown();
            return false;
        }
    }
    Log("audio engine ready: %u Hz%s", m_rate, headless ? " (headless)" : "");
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
    {
        std::lock_guard<std::mutex> lk(m_cmdMutex);
        m_pending.hasLoad = true;
        m_pending.path = Widen(path);
        m_pending.hint = hint;
        m_pending.hasSeek = startSec > 0.01;
        m_pending.seekSec = startSec;
    }
    m_posSec = startSec;
    m_durationSec = hint;
    m_hasTrack = true;
    m_loading = true;
    m_trackEnded = false;
    m_loadFailed = false;
    m_playing = autoplay;
    ++m_serial;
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
    double dur = m_durationSec.load();
    if (sec < 0) sec = 0;
    if (dur > 0 && sec > dur) sec = dur;
    {
        std::lock_guard<std::mutex> lk(m_cmdMutex);
        m_pending.hasSeek = true;
        m_pending.seekSec = sec;
    }
    m_posSec = sec;
    m_trackEnded = false;
    m_cv.notify_one();
}

// -------------------------------------------------------------------------------------------------
// Parameters
// -------------------------------------------------------------------------------------------------
void AudioEngine::setVolume(float v) {
    m_volume = std::clamp(v, 0.0f, 1.0f);
}
void AudioEngine::setSpeed(float s) {
    m_speed = std::clamp(s, 0.25f, 2.5f);
}
void AudioEngine::setPitch(float p) {
    m_pitch = std::clamp(p, 0.5f, 2.0f);
}
void AudioEngine::setEqEnabled(bool on) {
    m_eqEnabled = on;
}
void AudioEngine::setEqGain(int band, float db) {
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

// -------------------------------------------------------------------------------------------------
// Decoder thread
// -------------------------------------------------------------------------------------------------
void AudioEngine::startEpoch(double baseSec) {
    m_eofIdx.store(~0ull, std::memory_order_release);
    m_epochStart.store(m_ring.writePos(), std::memory_order_relaxed);
    m_epochBase.store(baseSec, std::memory_order_relaxed);
    m_epoch.fetch_add(1, std::memory_order_release);
}

void AudioEngine::decoderLoop() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    std::unique_ptr<IDecoder> dec;
    bool eof = false;
    uint64_t decoded = 0, total = 0;
    double epochBase = 0;
    std::vector<float> chunk(kChunk * 2);

    while (!m_quit.load()) {
        Pending p;
        bool have = false;
        {
            std::unique_lock<std::mutex> lk(m_cmdMutex);
            bool canFill = dec && !eof && m_ring.writable() >= kChunk;
            if (!m_pending.hasLoad && !m_pending.hasSeek && !canFill) m_cv.wait_for(lk, std::chrono::milliseconds(5));
            if (m_pending.hasLoad || m_pending.hasSeek) {
                p = m_pending;
                m_pending = Pending{};
                have = true;
            }
        }
        if (m_quit.load()) break;

        if (have && p.hasLoad) {
            dec.reset();
            eof = false;
            total = 0;
            auto t0 = std::chrono::steady_clock::now();
            auto d = CreateDecoderFor(p.path);
            if (d && d->open(p.path, m_rate)) {
                dec = std::move(d);
                total = dec->totalFrames();
                m_durationSec = total ? (double)total / m_rate : p.hint;
                double start = p.hasSeek ? p.seekSec : 0.0;
                if (start > 0) {
                    uint64_t frame = (uint64_t)(start * m_rate);
                    if (total && frame >= total) frame = 0, start = 0;
                    if (frame)
                        dec->seek(frame);
                    else
                        start = 0;
                }
                decoded = 0;
                epochBase = start;
                startEpoch(start);
                m_loading = false;
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
                              .count();
                Log("loaded %s (%lld ms to open)", Narrow(p.path).c_str(), (long long)ms);
            } else {
                Log("could not open %s", Narrow(p.path).c_str());
                m_hasTrack = false;
                m_playing = false;
                m_loading = false;
                m_loadFailed = true;
                startEpoch(0);
            }
        } else if (have && p.hasSeek && dec) {
            double dur = m_durationSec.load();
            double sec = std::max(0.0, p.seekSec);
            uint64_t frame = (uint64_t)(sec * m_rate);
            if (total && frame >= total) {
                // Seeking to the very end: the track simply finishes.
                eof = true;
                epochBase = (double)total / m_rate;
                decoded = 0;
                startEpoch(epochBase);
                m_eofIdx.store(m_ring.writePos(), std::memory_order_release);
            } else {
                dec->seek(frame);
                eof = false;
                decoded = 0;
                epochBase = sec;
                startEpoch(sec);
            }
            (void)dur;
        }

        if (dec && !eof) {
            for (int it = 0; it < 8 && !m_quit.load() && m_ring.writable() >= kChunk; ++it) {
                size_t got = dec->read(chunk.data(), kChunk);
                if (got == 0) {
                    eof = true;
                    if (!total) m_durationSec = epochBase + (double)decoded / m_rate;
                    m_eofIdx.store(m_ring.writePos(), std::memory_order_release);
                    break;
                }
                m_ring.write(chunk.data(), got);
                decoded += got;
                std::lock_guard<std::mutex> lk(m_cmdMutex);
                if (m_pending.hasLoad || m_pending.hasSeek) break;
            }
        }
    }
    CoUninitialize();
}

// -------------------------------------------------------------------------------------------------
// Audio callback
// -------------------------------------------------------------------------------------------------
void AudioEngine::render(float* out, uint32_t frames) {
    if (!m_initialised) {
        std::memset(out, 0, (size_t)frames * 2 * sizeof(float));
        return;
    }
    uint32_t done = 0;
    while (done < frames) {
        uint32_t n = std::min(frames - done, kBlock);
        renderBlock(out + (size_t)done * 2, n);
        done += n;
    }
}

void AudioEngine::renderBlock(float* out, uint32_t n) {
    Impl& I = *m;

    // 1. A seek / new track happened: drop whatever stale audio is queued.
    uint32_t ep = m_epoch.load(std::memory_order_acquire);
    if (ep != m_localEpoch) {
        m_localEpoch = ep;
        m_ring.setReadPos(m_epochStart.load(std::memory_order_relaxed));
        m_consumed = 0;
        m_base = m_epochBase.load(std::memory_order_relaxed);
        m_carry = 0;
        m_tail = -1;
        m_localEnded = false;
        I.stretch.reset();
        m_primeStretch = true;
        m_posSec.store(m_base, std::memory_order_relaxed);
    }

    bool wantPlay = m_playing.load(std::memory_order_relaxed) && m_localEpoch != 0;
    const float rampStep = 1.0f / (0.010f * (float)m_rate);

    if (!wantPlay && m_pauseGain <= 0.0f) {
        std::memset(out, 0, (size_t)n * 2 * sizeof(float));
        I.spectrum.decay(0.92f);
        return;
    }

    // 2. How much source audio does this block consume?
    float speed = m_speed.load(std::memory_order_relaxed);
    float pitch = m_pitch.load(std::memory_order_relaxed);
    bool tempo = std::fabs(speed - 1.0f) > 0.0005f || std::fabs(pitch - 1.0f) > 0.0005f;
    if (tempo != m_tempoActive) {
        m_tempoActive = tempo;
        if (tempo) {
            I.stretch.reset();
            m_primeStretch = true;
        }
    }
    uint32_t need = n;
    if (tempo) {
        double d = (double)n * speed + m_carry;
        need = (uint32_t)d;
        m_carry = d - need;
    } else {
        m_carry = 0;
    }

    uint64_t eofIdx = m_eofIdx.load(std::memory_order_acquire);
    bool atEof = eofIdx != ~0ull;
    size_t avail = m_ring.readable();
    if (atEof) {
        uint64_t left = eofIdx > m_ring.readPos() ? eofIdx - m_ring.readPos() : 0;
        avail = (size_t)std::min<uint64_t>(avail, left);
    }
    if (m_primeStretch && tempo) {
        // switching the stretcher on (or after a seek): feed it the start of the audio as pre-roll so its output begins
        // at once instead of after its latency of silence
        m_primeStretch = false;
        int L = I.stretch.outputSeekLength(speed);
        if (L > 0 && L <= (int)I.seekL.size() && avail >= (size_t)L + need) {
            m_ring.read(I.tmp.data(), (size_t)L);
            for (int i = 0; i < L; ++i) {
                I.seekL[(size_t)i] = I.tmp[(size_t)i * 2];
                I.seekR[(size_t)i] = I.tmp[(size_t)i * 2 + 1];
            }
            float* sp[2] = {I.seekL.data(), I.seekR.data()};
            I.stretch.outputSeek(sp, L);
            m_consumed += (uint64_t)L;
            avail -= (size_t)L;
        }
    }
    if (!tempo) m_primeStretch = false;
    uint32_t toRead = 0;
    if (wantPlay || m_pauseGain > 0.0f) toRead = (uint32_t)std::min<size_t>(need, avail);

    // Pausing fades out over the ramp instead of cutting: keep consuming while the gain is still > 0.
    m_ring.read(I.tmp.data(), toRead);
    for (uint32_t i = 0; i < toRead; ++i) {
        I.inL[i] = I.tmp[(size_t)i * 2];
        I.inR[i] = I.tmp[(size_t)i * 2 + 1];
    }
    for (uint32_t i = toRead; i < need; ++i) {
        I.inL[i] = 0;
        I.inR[i] = 0;
    }
    if (toRead < need && !atEof && m_consumed > 0 && wantPlay) m_underruns.fetch_add(1, std::memory_order_relaxed);

    m_consumed += toRead;
    m_posSec.store(m_base + (double)m_consumed / m_rate, std::memory_order_relaxed);

    bool exhausted = atEof && m_ring.readPos() >= eofIdx;

    // 3. Time-stretch / pitch-shift (bypassed entirely at 1.0x / 1.0x for bit-transparent playback).
    if (tempo) {
        float* ip[2] = {I.inL.data(), I.inR.data()};
        float* op[2] = {I.outL.data(), I.outR.data()};
        I.stretch.setTransposeFactor(pitch);
        I.stretch.process(ip, (int)need, op, (int)n);
    } else {
        std::memcpy(I.outL.data(), I.inL.data(), n * sizeof(float));
        std::memcpy(I.outR.data(), I.inR.data(), n * sizeof(float));
    }

    // 4. Equalizer
    if (m_eqEnabled.load(std::memory_order_relaxed)) {
        uint32_t v = m_eqVersion.load(std::memory_order_relaxed);
        if (v != m_eqSeen) {
            m_eqSeen = v;
            for (int b = 0; b < kEqBands; ++b) {
                float g = m_eqGain[b].load(std::memory_order_relaxed);
                m_eqActive[(size_t)b] = std::fabs(g) >= 0.05f;
                for (int c = 0; c < 2; ++c)
                    I.eq[c][b].setPeaking(eqFrequency(b), 1.414f, g, (float)m_rate);
            }
        }
        for (int b = 0; b < kEqBands; ++b) {
            if (!m_eqActive[(size_t)b]) continue;
            I.eq[0][b].process(I.outL.data(), (int)n);
            I.eq[1][b].process(I.outR.data(), (int)n);
        }
    }

    // 5. Volume (smoothed), pause/resume fade, soft limiter
    float vol = m_volume.load(std::memory_order_relaxed);
    float targetGain = wantPlay ? 1.0f : 0.0f;
    float volK = 1.0f - std::exp(-1.0f / (0.015f * (float)m_rate));
    for (uint32_t i = 0; i < n; ++i) {
        m_volSmoothed += (vol - m_volSmoothed) * volK;
        if (m_pauseGain < targetGain)
            m_pauseGain = std::min(targetGain, m_pauseGain + rampStep);
        else if (m_pauseGain > targetGain)
            m_pauseGain = std::max(targetGain, m_pauseGain - rampStep);
        float g = m_volSmoothed * m_volSmoothed * m_pauseGain;
        float l = SoftClip(I.outL[i] * g);
        float r = SoftClip(I.outR[i] * g);
        out[(size_t)i * 2] = l;
        out[(size_t)i * 2 + 1] = r;
        I.mono[i] = (l + r) * 0.5f;
    }
    I.spectrum.push(I.mono.data(), (int)n);

    // 7. End of track: let the stretcher's pipeline flush, then flag it for the UI thread.
    if (exhausted && !m_localEnded) {
        if (tempo) {
            if (m_tail < 0) m_tail = (int64_t)I.stretch.outputLatency() + I.stretch.inputLatency();
            m_tail -= n;
        } else {
            m_tail = 0;
        }
        if (m_tail <= 0) {
            m_localEnded = true;
            m_playing.store(false);
            m_trackEnded.store(true);
            m_posSec.store(m_durationSec.load());
        }
    }
}

}  // namespace vw
