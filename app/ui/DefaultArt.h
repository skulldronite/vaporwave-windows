// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Missing cover art shows a note drawn in code, in the chosen colour: a dark tile in the dark
// theme, a pale tile in the light one.
#include "ui/Widget.h"

namespace cr {

void DrawNoArt(Painter& p, Rect r, float radius);
void DrawNoArt(Painter& p, Rect r, float radius, Color accent);

// The note's chosen colour, so what is coloured after the cover (the glow behind it)
// matches it. Always true.
[[nodiscard]] bool NoArtAccent(float rgb[3]);

}  // namespace cr
