// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Switching between the light and the dark theme fades instead of jumping: just before the palette
// changes the window is painted once into a picture; that picture is drawn over the new look and
// fades out. (The glow behind the Now Playing cover belongs to Windows' compositor and is not in
// it.)
#include "core/Anim.h"
#include "gfx/Gfx.h"
#include "gfx/Text.h"
#include "ui/Widget.h"

namespace cr {

class ThemeFade {
 public:
  // paints `root` as it looks now; `size` is in DIPs
  void capture(const Gfx& gfx, TextEngine& text, Widget& root, Size size, float dpi);
  // draws the old picture over what was just painted; false once the fade is over
  bool paint(Painter& p, Size size);
  [[nodiscard]] bool active() const { return m_bitmap != nullptr; }

 private:
  ComPtr<ID2D1Bitmap1> m_bitmap;
  AnimatedFloat m_alpha{0};
};

}  // namespace cr
