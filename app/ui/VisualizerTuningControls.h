// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Panels.h"
#include "ui/VisualizerTuning.h"

#include <span>

namespace cr {
std::shared_ptr<SliderRow> MakeTuningRow(const std::wstring& name, double lo, double hi,
                                         double step, double def,
                                         std::function<std::wstring(double)> format,
                                         std::function<void(double)> change);
}  // namespace cr
