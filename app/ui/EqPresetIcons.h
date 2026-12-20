// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include "ui/Controls.h"
#include "ui/RowCache.h"

#include <vector>

namespace cr {
enum class EqIcon : uint8_t {
  Flat, Bass, Treble, Vocal, Rock, Pop, Electronic, Classical, Custom
};

// One stroke or fill of a preset icon, recorded once and replayed on every frame. Coordinates are
// in the icon's own 24 x 24 grid.
struct EqShape {
  enum class Kind : uint8_t { Path, Circle, Dot, Box };
  Kind kind = Kind::Path;
  ComPtr<ID2D1PathGeometry> path;  // Path
  Rect box;                        // Box
  Point centre;                    // Circle, Dot
  float radius = 0;                // Circle, Dot, and a Box's corner
  float width = 0;                 // stroke width (not used by Dot)
};

class EqPresetButton : public IconButton {
 public:
  EqPresetButton(EqIcon icon, std::function<void()> click);

 protected:
  void paintGlyph(Painter& painter, Rect rect, Color ink) override;

 private:
  void drawShapes(Painter& p, Color ink) const;  // the strokes, in the 24 x 24 grid
  RowCache m_cache;                              // a saved picture of the icon
  Color m_ink{.r = -1, .g = 0, .b = 0, .a = 1};  // the colour the picture was made in
  EqIcon m_icon;
  std::vector<EqShape> m_shapes;  // empty until the first paint
  bool m_built = false;
};
}  // namespace cr
