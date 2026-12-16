#pragma once
#include "library/VisualizerSettings.h"
#include "json/json.hpp"

namespace vw {
void LoadVisualizer(const nlohmann::json& json, VisualizerPreferences& preferences);
nlohmann::json SaveVisualizer(const VisualizerPreferences& preferences);
}  // namespace vw
