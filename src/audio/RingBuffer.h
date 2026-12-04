#pragma once
#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace vw {

// Single-producer / single-consumer lock-free ring of interleaved stereo float frames. Positions are
// absolute frame counters (never wrapped), so "how much is queued" is simply write - read.
class RingBuffer {
public:
    void init(size_t frameCapacityPow2) {
        if (!std::has_single_bit(frameCapacityPow2) || frameCapacityPow2 > m_buf.max_size() / 2)
            throw std::invalid_argument("ring capacity must be a representable power of two");
        m_cap = frameCapacityPow2;
        m_buf.assign(m_cap * 2, 0.0f);
        m_w.store(0);
        m_r.store(0);
    }
    size_t capacity() const { return m_cap; }
    uint64_t writePos() const { return m_w.load(std::memory_order_acquire); }
    uint64_t readPos() const { return m_r.load(std::memory_order_acquire); }
    size_t readable() const { return static_cast<size_t>(writePos() - readPos()); }
    size_t writable() const { return m_cap - readable(); }

    // Producer only.
    void write(const float* src, size_t frames) {
        if (frames == 0) return;
        uint64_t const w = m_w.load(std::memory_order_relaxed);
        auto const pos = static_cast<size_t>(w & (m_cap - 1));
        size_t const first = std::min(frames, m_cap - pos);
        std::memcpy(&m_buf[pos * 2], src, first * 2 * sizeof(float));
        if (frames > first) std::memcpy(m_buf.data(), src + first * 2, (frames - first) * 2 * sizeof(float));
        m_w.store(w + frames, std::memory_order_release);
    }

    // Consumer only.
    void read(float* dst, size_t frames) {
        if (frames == 0) return;
        uint64_t const r = m_r.load(std::memory_order_relaxed);
        auto const pos = static_cast<size_t>(r & (m_cap - 1));
        size_t const first = std::min(frames, m_cap - pos);
        std::memcpy(dst, &m_buf[pos * 2], first * 2 * sizeof(float));
        if (frames > first) std::memcpy(dst + first * 2, m_buf.data(), (frames - first) * 2 * sizeof(float));
        m_r.store(r + frames, std::memory_order_release);
    }
    // Consumer only: jumps the read position (used to drop stale data after a seek).
    void setReadPos(uint64_t pos) { m_r.store(pos, std::memory_order_release); }

private:
    std::vector<float> m_buf;
    size_t m_cap = 0;
    std::atomic<uint64_t> m_w{0}, m_r{0};
};

}  // namespace vw
