// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include "ui/VisualizerTuning.h"

#include <span>

namespace cr {
float VisualizerEnvelope(float previous, float target, float dt,
                         const VisualizerTuning& tuning);
// Position is in measured-band coordinates, independent of display width/height.
float SampleVisualizer(std::span<const float> values, float position);
float VisualizerBarHeight(float level, float viewportHeight, const VisualizerTuning& tuning);
}  // namespace cr
