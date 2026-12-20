// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <span>
namespace cr {
float NetworkPooledLevel(std::span<const float> measured, int bar, int bars);
float NetworkShoulderLevel(std::span<const float> measured, int bar, int bars,
                           float blend, int width);
float NetworkBlendedLevel(std::span<const float> measured, int bar, int bars,
                          float blend, float width);
float NetworkFlutter(float previous, float target, float dt, float reduction);
float NetworkHeight(float level, float viewportHeight, float fullness);
}  // namespace cr
