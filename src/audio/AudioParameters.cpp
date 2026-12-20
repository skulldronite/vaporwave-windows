// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/AudioEngine.h"

#include <algorithm>

namespace vw {

void AudioEngine::ParameterRamp::reset(float value) {
  current = target = start = value;
  elapsed = duration = 0;
}

float AudioEngine::ParameterRamp::advance(float value, uint32_t frames, uint32_t rate) {
  if (value != target) {
    start = current;
    target = value;
    elapsed = 0;
    duration = std::max(uint32_t{1}, rate / 4);  // 250 ms, independent of callback size.
  }
  if (!moving()) return current;
  float const previous = current;
  elapsed += std::min(frames, duration - elapsed);
  float const progress = static_cast<float>(elapsed) / static_cast<float>(duration);
  float const ease = progress * progress * (3.0f - 2.0f * progress);
  current = elapsed == duration ? target : start + (target - start) * ease;
  // Use the block's mean parameter; short transition blocks keep the audible steps very small.
  return (previous + current) * 0.5f;
}

}  // namespace vw
