// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A saved picture of a widget that rarely changes (a track row in a long list). Scrolling then
// copies one bitmap per row instead of laying out and drawing every label and icon again, which
// is what made scrolling expensive. The picture is made only once the widget has looked the same
// for two frames in a row, and is dropped when anything it shows changes.
#include "ui/Widget.h"

#include <functional>

namespace cr {

class RowCache {
 public:
  using Live = std::function<void(Painter&)>;

  // Something the widget shows has changed: the saved picture is out of date.
  void touch() { ++m_epoch; }

  // Draws the widget (of size `size`) at the painter's current origin. `settled` says nothing on it
  // is animating or being hovered, so a saved picture is allowed. `live` draws the widget itself,
  // in its own coordinates. Preserve the parent's fractional position during motion; cached
  // pictures use linear sampling so they follow the same smooth path as live widgets.
  void paint(Painter& p, Size size, bool settled, const Live& live);

 private:
  struct Key {
    uint32_t epoch = 0, gfx = 0, palette = 0;
    int w = 0, h = 0;
    bool operator==(const Key&) const = default;
  };
  bool capture(Painter& p, const Key& key, float scale, const Live& live);

  ComPtr<ID2D1Bitmap1> m_bmp;
  Key m_have;  // what the bitmap shows (epoch 0: nothing)
  Key m_seen;  // what the last frame showed
  uint32_t m_epoch = 1;
};

}  // namespace cr
