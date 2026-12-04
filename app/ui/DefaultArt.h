#pragma once
// The picture shown for songs without cover art: one outlined music note (the eighth-note character
// of the Windows symbol font, stretched a little wider) on a quiet tile - white outline on the dark
// theme, black on the light one. It is drawn as a vector outline, so it is sharp at every size
// (list thumbnail up to the full-screen player).
#include "ui/Widget.h"

namespace cr {

void DrawNoArt(Painter& p, Rect r, float radius);

}  // namespace cr
