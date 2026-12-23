// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Controls.h"

namespace cr {
void IconButton::paintMorph(Painter& painter, Rect rect, Color ink) {
  float const t = m_morph.value(), scale = m_icon / 24.0f;
  float const x = (rect.w - m_icon) / 2, y = (rect.h - m_icon) / 2;
  // The outline only changes while the play / pause animation runs: keep it between frames.
  if (m_morphShape == nullptr || m_morphKey[0] != t || m_morphKey[1] != x || m_morphKey[2] != y ||
      m_morphKey[3] != scale) {
    static constexpr float pause[2][4][2] = {{{5, 4}, {10, 4}, {10, 20}, {5, 20}},
                                             {{14, 4}, {19, 4}, {19, 20}, {14, 20}}};
    static constexpr float playShapes[2][4][2] = {
        {{7, 3}, {13.5f, 7.5f}, {13.5f, 16.5f}, {7, 21}},
        {{13.5f, 7.5f}, {20, 12}, {20, 12}, {13.5f, 16.5f}}};
    ComPtr<ID2D1PathGeometry> geometry;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(H()->gfx().d2d()->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink)))
      return;
    sink->SetFillMode(D2D1_FILL_MODE_WINDING);
    // One rasterization cancels the shared edge instead of blending two antialiased edges.
    for (int half = 0; half < 2; ++half) {
      for (int corner = 0; corner < 4; ++corner) {
        auto const* a = pause[half][corner];
        auto const* b = playShapes[half][corner];
        auto const point = D2D1::Point2F(x + (a[0] + (b[0] - a[0]) * t) * scale,
                                         y + (a[1] + (b[1] - a[1]) * t) * scale);
        if (corner == 0)
          sink->BeginFigure(point, D2D1_FIGURE_BEGIN_FILLED);
        else
          sink->AddLine(point);
      }
      sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    }
    if (FAILED(sink->Close())) return;
    m_morphShape = std::move(geometry);
    m_morphKey[0] = t;
    m_morphKey[1] = x;
    m_morphKey[2] = y;
    m_morphKey[3] = scale;
  }
  painter.fillGeometry(m_morphShape.Get(), ink);
}
}  // namespace cr
