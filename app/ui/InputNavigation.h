// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/WidgetPrimitives.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>

namespace cr {
enum class PadAction : uint8_t {
  Left,
  Right,
  Up,
  Down,
  Accept,
  Back,
  Context,
  PlayPause,
  Previous,
  Next,
  Player,
  PauseAnywhere,
  VolumeDown,
  VolumeUp,
  Mute,
  LetterJump
};

// Deterministic repeat state: navigation repeats, commands only fire on their leading edge.
// A held direction speeds up the longer it is held, so a long list can be crossed quickly.
struct InputRepeat {
  unsigned held = 0;
  double next = 0;
  int repeats = 0;
  unsigned update(unsigned value, unsigned repeatable, double now) {
    unsigned fired = value & ~held;
    if (value != held) {
      next = now + 380;
      repeats = 0;
    } else if ((value != 0u) && now >= next) {
      fired |= value & repeatable;
      int interval = 40;  // the repeat speeds up the longer the direction is held
      if (repeats < 5)
        interval = 110;
      else if (repeats < 14)
        interval = 66;
      next = now + interval;
      ++repeats;
    }
    held = value;
    return fired;
  }
  void reset(unsigned value = 0) {
    held = value;
    repeats = 0;
    next = std::numeric_limits<double>::infinity();
  }
};

inline int StickDirection(short value, int deadZone = 10000) {
  if (value > deadZone) return 1;
  return value < -deadZone ? -1 : 0;
}

// How far a stick is pushed past its dead zone, 0 (inside) to 1 (fully tilted), with a curve so
// light pushes scroll slowly and precisely while a full push crosses a list quickly.
inline float StickScrollSpeed(short value, int deadZone = 12000) {
  float const tilt = (std::abs(static_cast<float>(value)) - static_cast<float>(deadZone)) /
                     (32767.0f - static_cast<float>(deadZone));
  float const t = std::clamp(tilt, 0.0f, 1.0f);
  return t * t;
}

// Edge-based spatial navigation: the nearest control in the pressed direction. A control whose
// span overlaps the current one (same row or column) always beats one that does not, so a wide
// row can reach a small button beside its text, and a small button can reach a wide row.
inline int DirectionalTarget(std::span<const Rect> rects, Rect from, int dx, int dy) {
  float const fromX = from.x + from.w / 2;
  float const fromY = from.y + from.h / 2;
  int result = -1;
  float best = std::numeric_limits<float>::infinity();
  for (size_t i = 0; i < rects.size(); ++i) {
    auto const r = rects[i];
    float const x = r.x + r.w / 2 - fromX;
    float const y = r.y + r.h / 2 - fromY;
    if (x * static_cast<float>(dx) + y * static_cast<float>(dy) < 1) continue;
    float gap = 0, side = 0, offset = 0;
    if (dx != 0) {
      gap = dx > 0 ? r.x - (from.x + from.w) : from.x - (r.x + r.w);
      side = std::max({r.y - (from.y + from.h), from.y - (r.y + r.h), 0.0f});
      offset = std::abs(y);
    } else {
      gap = dy > 0 ? r.y - (from.y + from.h) : from.y - (r.y + r.h);
      side = std::max({r.x - (from.x + from.w), from.x - (r.x + r.w), 0.0f});
      offset = std::abs(x);
    }
    float const score = std::max(gap, 0.0f) + side * 4 + offset * 0.5f;
    if (score < best) {
      best = score;
      result = static_cast<int>(i);
    }
  }
  return result;
}
}  // namespace cr
