#include "audio/AudioEngineInternal.h"
#include "audio/Decoder.h"
#include "util/Apartment.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace vw {

namespace {
constexpr size_t kChunk = 4096;
}  // namespace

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
    const ComApartment apartment;
    if (!apartment.ok()) {
        m_playing = false;
        m_loadFailed = true;
        m_loading = false;
        return;
    }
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
            bool const canFill = dec && !eof && m_ring.writable() >= kChunk;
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
            if (p.path.empty()) {
                std::scoped_lock const commandLock(m_cmdMutex);
                if (p.serial != m_serial.load()) continue;
                m_hasTrack = false;
                startEpoch(0);
                m_loading = false;
                continue;
            }
            auto const t0 = std::chrono::steady_clock::now();
            auto d = CreateDecoderFor(p.path);
            bool const opened = d && d->open(p.path, m_rate);
            std::scoped_lock const commandLock(m_cmdMutex);
            if (p.serial != m_serial.load()) continue;  // a newer load/clear owns all published transport state
            if (opened) {
                dec = std::move(d);
                total = dec->totalFrames();
                m_durationSec = (total != 0u) ? static_cast<double>(total) / m_rate : p.hint;
                double start = p.hasSeek ? p.seekSec : 0.0;
                if (start > 0) {
                    auto frame = static_cast<uint64_t>(start * m_rate);
                    if ((total != 0u) && frame >= total) frame = 0, start = 0;
                    if (frame != 0u) {
                        if (!dec->seek(frame)) {
                            Log("audio: resume seek rejected; starting at the beginning");
                            if (!dec->open(p.path, m_rate)) {
                                dec.reset();
                                m_hasTrack = false;
                                m_playing = false;
                                m_loadFailed = true;
                                m_posSec = 0;
                                m_durationSec = 0;
                                startEpoch(0);
                                m_loading = false;
                                continue;
                            }
                            start = 0;
                        }
                    } else
                        start = 0;
                }
                m_posSec = start;
                decoded = 0;
                epochBase = start;
                startEpoch(start);
                m_loading = false;
                auto const ms =
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
                        .count();
                Log("loaded {} ({} ms to open)", Narrow(p.path).c_str(), static_cast<long long>(ms));
            } else {
                Log("could not open {}", Narrow(p.path).c_str());
                m_hasTrack = false;
                m_playing = false;
                m_loadFailed = true;
                m_posSec = 0;
                m_durationSec = 0;
                startEpoch(0);
                m_loading = false;
            }
        } else if (have && p.hasSeek && dec) {
            double const sec = std::max(0.0, p.seekSec);
            auto const frame = static_cast<uint64_t>(sec * m_rate);
            if ((total != 0u) && frame >= total) {
                // Seeking to the very end: the track simply finishes.
                eof = true;
                epochBase = static_cast<double>(total) / m_rate;
                decoded = 0;
                startEpoch(epochBase);
                m_eofIdx.store(m_ring.writePos(), std::memory_order_release);
            } else {
                if (!dec->seek(frame)) {
                    Log("audio: seek rejected by decoder");
                    continue;
                }
                eof = false;
                decoded = 0;
                epochBase = sec;
                startEpoch(sec);
            }
        }

        if (dec && !eof) {
            for (int it = 0; it < 8 && !m_quit.load() && m_ring.writable() >= kChunk; ++it) {
                size_t const got = dec->read(chunk.data(), kChunk);
                if (got == 0) {
                    eof = true;
                    if (total == 0u) m_durationSec = epochBase + static_cast<double>(decoded) / m_rate;
                    m_eofIdx.store(m_ring.writePos(), std::memory_order_release);
                    break;
                }
                m_ring.write(chunk.data(), got);
                decoded += got;
                std::scoped_lock const lk(m_cmdMutex);
                if (m_pending.hasLoad || m_pending.hasSeek) break;
            }
        }
    }
}

}  // namespace vw
