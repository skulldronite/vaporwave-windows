// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Children in equal columns (one to maxColumns, as many as fit), row by row: the shortcut tiles.
#include "ui/Widget.h"

namespace cr {

class TileGrid : public Widget {
 public:
  float minColumnWidth = 300, hGap = 28, vGap = 12;
  int maxColumns = 3;
  Size measure(Size avail) override { return Size{.w = avail.w, .h = flow(avail.w, false)}; }
  void arrange(Rect r) override {
    m_bounds = r;
    flow(r.w, true);
  }

 private:
  float flow(float w, bool place);
};

}  // namespace cr
