// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/WidgetPrimitives.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

namespace cr {
enum class PadAction { Left, Right, Up, Down, Accept, Back, Context, PlayPause, Previous, Next, Player };

// Deterministic repeat state: navigation repeats, commands only fire on their leading edge.
struct InputRepeat {
  unsigned held = 0;
  double next = 0;
  unsigned update(unsigned value, unsigned repeatable, double now) {
    unsigned fired = value & ~held;
    if (value != held) next = now + 380;
    else if (value && now >= next) { fired |= value & repeatable; next = now + 110; }
    held = value;
    return fired;
  }
  void reset(unsigned value = 0) { held = value; next = std::numeric_limits<double>::infinity(); }
};

inline int StickDirection(short value, int deadZone = 10000) {
  return value > deadZone ? 1 : value < -deadZone ? -1 : 0;
}

// Center-to-center spatial navigation, favoring controls in the same row or column.
inline int DirectionalTarget(std::span<const Rect> rects, Rect from, int dx, int dy) {
  int result = -1;
  float best = std::numeric_limits<float>::infinity();
  for (size_t i = 0; i < rects.size(); ++i) {
    auto const r = rects[i];
    float const x = r.x + r.w / 2 - from.x - from.w / 2;
    float const y = r.y + r.h / 2 - from.y - from.h / 2;
    float const forward = x * static_cast<float>(dx) + y * static_cast<float>(dy);
    float const side = std::abs(x * static_cast<float>(dy) - y * static_cast<float>(dx));
    if (forward < 1) continue;
    float const score = forward + side * 3 + side * side / std::max(1.0f, forward);
    if (score < best) { best = score; result = static_cast<int>(i); }
  }
  return result;
}
}  // namespace cr
