// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/VisualizerJson.h"

#include <algorithm>
#include <cmath>

namespace vw {
using nlohmann::json;
namespace {
float Number(const json& j, const char* key, float fallback, float low, float high) {
  if (!j.contains(key) || !j[key].is_number()) return fallback;
  float const value = j[key].get<float>();
  return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}
void LoadPresets(const json& j, std::array<VisualizerPreset, 2>& presets) {
  if (!j.is_array()) return;
  for (size_t profile = 0; profile < presets.size() && profile < j.size(); ++profile) {
    auto const& entry = j[profile];
    if (!entry.is_object()) continue;
    auto& preset = presets[profile];
    preset.bars = Number(entry, "bars", preset.bars, 0.25f, 4);
    if (!entry.contains("views") || !entry["views"].is_array()) continue;
    for (size_t i = 0; i < 2 && i < entry["views"].size(); ++i) {
      auto const& view = entry["views"][i];
      if (!view.is_object()) continue;
      auto& value = preset.views[i];
      value.height = Number(view, "height", value.height, 20, 200);
      value.variation = Number(view, "variation", value.variation, 0.5f, 3);
      value.rise = Number(view, "rise", value.rise, 0, profile == 0 ? 250.0f : 300.0f);
      value.fall = Number(view, "fall", value.fall, 0, profile == 0 ? 250.0f : 400.0f);
      value.flutter = Number(view, "flutter", value.flutter, 0, 100);
      value.fullness = Number(view, "fullness", value.fullness, 0, 100);
      value.blend = Number(view, "blend", value.blend, 0, 150);
      value.width = std::round(Number(view, "width", value.width, 0, 8));
    }
  }
}
json Presets(const std::array<VisualizerPreset, 2>& presets) {
  json result = json::array();
  for (auto const& preset : presets) {
    json views = json::array();
    for (auto const& v : preset.views)
      views.push_back({{"height", v.height},
                       {"variation", v.variation},
                       {"rise", v.rise},
                       {"fall", v.fall},
                       {"flutter", v.flutter},
                       {"fullness", v.fullness},
                       {"blend", v.blend},
                       {"width", v.width}});
    result.push_back({{"bars", preset.bars}, {"views", views}});
  }
  return result;
}
}  // namespace
void LoadVisualizer(const json& j, VisualizerPreferences& p) {
  if (!j.is_object()) return;
  if (j.contains("enabled") && j["enabled"].is_boolean()) p.enabled = j["enabled"];
  if (j.contains("edited") && j["edited"].is_boolean()) p.edited = j["edited"];
  if (j.contains("selected") && j["selected"].is_number_integer())
    p.selected = static_cast<VisualizerProfile>(std::clamp(j["selected"].get<int>(), 0, 1));
  if (j.contains("profiles")) LoadPresets(j["profiles"], p.profiles);
  bool snapshot = j.contains("previous") && j["previous"].is_array() && j["previous"].size() == 2;
  if (snapshot)
    for (auto const& entry : j["previous"])
      snapshot = snapshot && entry.is_object() && entry.contains("views") &&
                 entry["views"].is_array() && entry["views"].size() == 2 &&
                 entry["views"][0].is_object() && entry["views"][1].is_object();
  if (snapshot) {
    LoadPresets(j["previous"], p.previous);
    p.hasPrevious = true;
  }
}
json SaveVisualizer(const VisualizerPreferences& preferences) {
  json j{{"enabled", preferences.enabled},
         {"edited", preferences.edited},
         {"selected", static_cast<int>(preferences.selected)},
         {"profiles", Presets(preferences.profiles)}};
  if (preferences.hasPrevious) j["previous"] = Presets(preferences.previous);
  return j;
}
}  // namespace vw
