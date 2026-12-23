// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "library/VisualizerSettings.h"

#include <memory>
namespace cr {
class Widget;
using VisualizerMode = vw::VisualizerProfile;
using VisualizerTuning = vw::VisualizerView;
constexpr int kVisualizerModes = 2;
VisualizerMode& LiveVisualizerMode();
vw::VisualizerPreferences& VisualizerPreferences();
vw::VisualizerPreset& LiveVisualizerPreset();
VisualizerTuning& LiveVisualizerTuning(bool preview = false);
VisualizerTuning VisualizerDefaults(VisualizerMode mode, bool preview = false);
const wchar_t* VisualizerModeName(VisualizerMode mode);
int VisualizerBarCount(float previewWidth, float multiplier = 1);
void SetVisualizerPreviewWidth(float width);
float VisualizerPreviewWidth();
void SetVisualizerExpansion(float amount);
VisualizerTuning RenderVisualizerTuning();
bool& PreviewVisualizerTuningOpen();
bool& ExpandedVisualizerTuningOpen();
void SaveVisualizerEdit();
bool PresentVisualizerTuner(Widget& panel, bool open);
std::shared_ptr<Widget> MakeVisualizerTuningPanel();
}  // namespace cr
