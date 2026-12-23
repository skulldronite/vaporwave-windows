// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <atomic>
#include <cstdint>

namespace vw {
struct AudioEpoch {
  uint64_t generation = 0, start = 0, seekId = 0, serial = 0, eof = ~0ull;
  double base = 0;
};

// One decoder writer, one callback reader. Atomic fields avoid data races when a
// publication overlaps a read; the sequence rejects mixed generations. A callback
// makes one bounded attempt, never waits or spins on a suspended decoder thread.
class AudioEpochMailbox {
 public:
  void publish(const AudioEpoch& value) {
    m_sequence.fetch_add(1);
    m_generation.store(value.generation);
    m_start.store(value.start);
    m_seekId.store(value.seekId);
    m_serial.store(value.serial);
    m_eof.store(value.eof);
    m_base.store(value.base);
    m_sequence.fetch_add(1);
  }
  bool tryRead(AudioEpoch& value) const {
    uint64_t const before = m_sequence.load();
    if ((before & 1U) != 0u) return false;
    AudioEpoch const snapshot{.generation = m_generation.load(),
                              .start = m_start.load(),
                              .seekId = m_seekId.load(),
                              .serial = m_serial.load(),
                              .eof = m_eof.load(),
                              .base = m_base.load()};
    if (m_sequence.load() != before) return false;
    value = snapshot;
    return true;
  }

 private:
  // Sequential consistency keeps the payload reads inside the sequence checks in
  // the C++ memory model as well as on x64 and ARM64. All operations are lock-free.
  static_assert(std::atomic<uint64_t>::is_always_lock_free);
  static_assert(std::atomic<double>::is_always_lock_free);
  std::atomic<uint64_t> m_sequence{0}, m_generation{0}, m_start{0}, m_seekId{0}, m_serial{0},
      m_eof{~0ull};
  std::atomic<double> m_base{0};
};
}  // namespace vw
