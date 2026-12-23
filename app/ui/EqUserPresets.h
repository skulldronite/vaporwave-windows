// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The equaliser's own saved presets ("My presets"): one menu to apply, save, rename and delete.
#include "ui/Controls.h"

#include <array>
#include <functional>

namespace cr {

using EqGains = std::array<float, 10>;

// The matching saved sound, if any; used by the permanent custom-presets control.
std::wstring EqPresetName(const EqGains& gains);

// Opens the menu with its top-left at `at`. `current` is what the sliders show now; `apply` gets
// the gains of a saved preset the user picked.
void ShowEqPresetMenu(Point at, const EqGains& current,
                      const std::function<void(const EqGains&)>& apply);

}  // namespace cr
