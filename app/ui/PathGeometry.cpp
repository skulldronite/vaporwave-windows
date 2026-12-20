// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/PathGeometry.h"

namespace cr {

ComPtr<ID2D1PathGeometry> MakePolyPath(std::span<const Point> points, bool closed) {
  if (points.size() < 2 || H() == nullptr) return nullptr;
  ComPtr<ID2D1PathGeometry> geometry;
  ComPtr<ID2D1GeometrySink> sink;
  if (FAILED(H()->gfx().d2d()->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink)))
    return nullptr;
  sink->SetFillMode(D2D1_FILL_MODE_WINDING);
  sink->BeginFigure(D2D1::Point2F(points[0].x, points[0].y),
                    closed ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
  for (size_t i = 1; i < points.size(); ++i)
    sink->AddLine(D2D1::Point2F(points[i].x, points[i].y));
  sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
  return SUCCEEDED(sink->Close()) ? geometry : nullptr;
}

ComPtr<ID2D1StrokeStyle> MakeRoundStroke() {
  if (H() == nullptr) return nullptr;
  ComPtr<ID2D1StrokeStyle> style;
  if (FAILED(H()->gfx().d2d()->CreateStrokeStyle(
          D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                      D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND),
          nullptr, 0, &style)))
    return nullptr;
  return style;
}

}  // namespace cr
