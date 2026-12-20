// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Controls.h"

namespace cr {
class VolumeButton : public IconButton {
 public:
  VolumeButton(float iconSize, float box, std::function<void()> click);
  void setLevel(float volume);

 protected:
  void paintGlyph(Painter& painter, Rect rect, Color ink) override;

 private:
  // The speaker and its three sound waves are built once and redrawn from these; the waves change
  // shape only while the mute animation runs.
  void buildShapes(Rect rect, float muted);
  float m_size;
  int m_level = -1;
  AnimatedFloat m_muted{0};
  AnimatedFloat m_bars[3]{AnimatedFloat{1}, AnimatedFloat{1}, AnimatedFloat{1}};
  ComPtr<ID2D1PathGeometry> m_body, m_waves[3];
  ComPtr<ID2D1StrokeStyle> m_stroke;
  float m_builtMuted = -1, m_builtW = -1, m_builtH = -1;
};
}  // namespace cr
