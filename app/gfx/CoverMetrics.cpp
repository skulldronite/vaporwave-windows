// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/CoverMetrics.h"

#include "util/Env.h"
#include "util/Log.h"

#include <array>
#include <atomic>

namespace cr {
namespace {
std::array<std::atomic<uint64_t>, 5>& Counts() {
  static std::array<std::atomic<uint64_t>, 5> value{};
  return value;
}
}  // namespace
void CountCover(CoverEvent event, std::string_view key) {
  auto const i = static_cast<size_t>(event);
  Counts()[i].fetch_add(1, std::memory_order_relaxed);
  static bool const logging = vw::HasEnvVar(L"VW_COVERLOG");
  if (logging) {
    static constexpr const char* names[] = {"source", "decode", "disk", "memory", "joined"};
    vw::Log("cover-cache: {} {}", names[i], key);
  }
}
CoverCounts ReadCoverCounts() {
  return {.sourceReads = Counts()[0].load(),
          .decodes = Counts()[1].load(),
          .diskHits = Counts()[2].load(),
          .memoryHits = Counts()[3].load(),
          .joins = Counts()[4].load()};
}
void ResetCoverCounts() {
  for (auto& value : Counts())
    value.store(0);
}
}  // namespace cr
