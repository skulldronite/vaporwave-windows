// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
#include <string_view>

namespace cr {
enum class CoverEvent : uint8_t { SourceRead, Decode, DiskHit, MemoryHit, Joined };
struct CoverCounts {
  uint64_t sourceReads = 0, decodes = 0, diskHits = 0, memoryHits = 0, joins = 0;
};
// Thread-safe diagnostic counters; VW_COVERLOG=1 also logs individual events and keys.
void CountCover(CoverEvent event, std::string_view key);
CoverCounts ReadCoverCounts();
void ResetCoverCounts();
}  // namespace cr
