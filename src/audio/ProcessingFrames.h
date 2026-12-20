// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cmath>
#include <cstddef>

namespace vw {
// Shared source/output clock for live and offline Signalsmith processing.
inline size_t ProcessingFrames(size_t output, float speed, double& carry) {
  double const frames = static_cast<double>(output) * speed + carry;
  auto const count = static_cast<size_t>(frames);
  carry = frames - static_cast<double>(count);
  return count;
}
}  // namespace vw
