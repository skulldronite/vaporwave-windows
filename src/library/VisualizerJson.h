// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "json/json.hpp"
#include "library/VisualizerSettings.h"

namespace vw {
void LoadVisualizer(const nlohmann::json& json, VisualizerPreferences& preferences);
nlohmann::json SaveVisualizer(const VisualizerPreferences& preferences);
}  // namespace vw
