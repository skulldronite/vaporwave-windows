// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A cover's colour is used in two ways:
//   fill - behind an icon (the play circle): the cover's own bright, rich colour, the way the
//          Android app uses it, deepened for consistent white onFill controls
//   ink  - drawn on the player's own dark (or light) surface (seek and volume bars, active glyphs,
//          lyric highlight, the glow): the same colour, moved only as far as the surface needs
// A colourless cover uses the current theme accent instead of indistinguishable grey controls.
#include "ui/Theme.h"

namespace cr {

struct AccentRoles {
  Color fill;
  Color ink;
  Color onFill;
};

// WCAG contrast ratio (1..21) between two colours
[[nodiscard]] float ContrastRatio(Color a, Color b);
[[nodiscard]] Color ReadableAccentInk(Color seed, Color surface, float target = 4.5f);

// Selected navigation text is drawn on a translucent accent over the window background.
[[nodiscard]] Color NavigationInk(const Palette& palette);

// The roles for `cover` on the current palette (cached: the same colour is asked for every frame).
[[nodiscard]] AccentRoles AccentRolesFor(Color cover);

// The same, for an explicit surface the colours are drawn on (tests, other palettes).
[[nodiscard]] AccentRoles DeriveAccentRoles(Color cover, Color surface, bool darkTheme,
                                            Color themeAccent);

// Interpolate already protected endpoint colours, avoiding discrete contrast corrections in flight.
[[nodiscard]] AccentRoles MixAccentRoles(const AccentRoles& a, const AccentRoles& b, float t);

// the white that goes on a fill
inline constexpr Color kOnFill{.r = 1, .g = 1, .b = 1, .a = 1};

}  // namespace cr
