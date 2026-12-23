// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A controller-friendly editor for a time field such as the Transformer's trim start and end:
// nudge buttons (a tenth of a second up to ten seconds) and a number pad, no typing required.
#include "ui/TextInput.h"

namespace cr {
std::wstring FormatTrimTime(double seconds);                    // m:ss.mmm
bool ParseTrimTime(const std::wstring& text, double& seconds);  // m:ss.mmm, m:ss or plain seconds
void ShowTimeEditor(const std::shared_ptr<TextInput>& field, const std::shared_ptr<Widget>& parent,
                    double maxSeconds);
}  // namespace cr
