// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

// Keep the dark icon first: Explorer and existing shortcuts retain the default identity.
// The resource compiler reads only the preprocessor form; C++ gets typed constants.
#ifdef RC_INVOKED
#define VW_ICON_DARK 1
#define VW_ICON_LIGHT 2
#else
inline constexpr int VW_ICON_DARK = 1;
inline constexpr int VW_ICON_LIGHT = 2;
#endif
