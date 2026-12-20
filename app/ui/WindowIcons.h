// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include <windows.h>

namespace cr {
// Cached icons stay alive for the UI thread's lifetime.
void ApplyWindowIcons(HWND window, bool dark);
}  // namespace cr
