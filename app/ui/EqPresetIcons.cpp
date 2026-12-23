// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/EqPresetIcons.h"

#include "ui/PathGeometry.h"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace cr {
namespace {
using Shapes = std::vector<EqShape>;

void AddPath(Shapes& out, ComPtr<ID2D1PathGeometry> path, float width) {
  if (path == nullptr) return;
  EqShape s;
  s.kind = EqShape::Kind::Path;
  s.path = std::move(path);
  s.width = width;
  out.push_back(std::move(s));
}
void Line(Shapes& out, std::initializer_list<Point> points, float width = 1.7f) {
  AddPath(out, MakePolyPath(std::span<const Point>(points.begin(), points.size()), false), width);
}
void Circle(Shapes& out, float x, float y, float radius, float width = 1.7f) {
  EqShape s;
  s.kind = EqShape::Kind::Circle;
  s.centre = Point{.x = x, .y = y};
  s.radius = radius;
  s.width = width;
  out.push_back(std::move(s));
}
void Dot(Shapes& out, float x, float y, float radius) {
  EqShape s;
  s.kind = EqShape::Kind::Dot;
  s.centre = Point{.x = x, .y = y};
  s.radius = radius;
  out.push_back(std::move(s));
}
void Box(Shapes& out, Rect box, float corner, float width = 1.7f) {
  EqShape s;
  s.kind = EqShape::Kind::Box;
  s.box = box;
  s.radius = corner;
  s.width = width;
  out.push_back(std::move(s));
}
// An outline with curves: `draw` adds the segments to the open figure's sink.
template <class Draw>
void Curved(Shapes& out, D2D1_POINT_2F start, D2D1_FIGURE_END end, float width, Draw draw) {
  ComPtr<ID2D1PathGeometry> path;
  ComPtr<ID2D1GeometrySink> sink;
  if (FAILED(H()->gfx().d2d()->CreatePathGeometry(&path)) || FAILED(path->Open(&sink))) return;
  sink->BeginFigure(start, D2D1_FIGURE_BEGIN_HOLLOW);
  draw(*sink.Get());
  sink->EndFigure(end);
  if (SUCCEEDED(sink->Close())) AddPath(out, std::move(path), width);
}
void Guitar(Shapes& out) {
  Curved(out, {.x = 7, .y = 12}, D2D1_FIGURE_END_CLOSED, 1.7f, [](ID2D1GeometrySink& sink) {
    sink.AddBezier(D2D1::BezierSegment({.x = 2, .y = 12}, {.x = 1, .y = 18}, {.x = 5, .y = 21}));
    sink.AddBezier(D2D1::BezierSegment({.x = 9, .y = 24}, {.x = 14, .y = 19}, {.x = 12, .y = 16}));
    sink.AddLine({.x = 11, .y = 14});
    sink.AddLine({.x = 18, .y = 7});
    sink.AddLine({.x = 20, .y = 7});
    sink.AddLine({.x = 22, .y = 3});
    sink.AddLine({.x = 20, .y = 1});
    sink.AddLine({.x = 16, .y = 4});
    sink.AddLine({.x = 16, .y = 6});
    sink.AddLine({.x = 9, .y = 13});
    sink.AddLine({.x = 9, .y = 10});
    sink.AddBezier(D2D1::BezierSegment({.x = 7, .y = 9}, {.x = 6, .y = 10}, {.x = 7, .y = 12}));
  });
  Line(out, {{.x = 6, .y = 18}, {.x = 18, .y = 5}}, 1.1f);
  Line(out, {{.x = 5, .y = 17}, {.x = 8, .y = 20}});
}
void HandheldMic(Shapes& out) {
  Circle(out, 15, 6, 4.5f);
  Line(out, {{.x = 12, .y = 10}, {.x = 5, .y = 18}, {.x = 8, .y = 20}, {.x = 15, .y = 11}});
  Line(out, {{.x = 12, .y = 3}, {.x = 18, .y = 8}}, 1.0f);
  Line(out, {{.x = 11, .y = 6}, {.x = 16, .y = 10}}, 1.0f);
  Curved(out, {.x = 6, .y = 20}, D2D1_FIGURE_END_OPEN, 1.5f, [](ID2D1GeometrySink& sink) {
    sink.AddBezier(D2D1::BezierSegment({.x = 3, .y = 24}, {.x = 14, .y = 24}, {.x = 13, .y = 19}));
  });
}
void Piano(Shapes& out) {
  Curved(out, {.x = 4, .y = 15}, D2D1_FIGURE_END_CLOSED, 1.7f, [](ID2D1GeometrySink& sink) {
    sink.AddLine({.x = 4, .y = 3});
    sink.AddBezier(D2D1::BezierSegment({.x = 18, .y = 1}, {.x = 24, .y = 8}, {.x = 17, .y = 12}));
    sink.AddLine({.x = 17, .y = 19});
    sink.AddLine({.x = 4, .y = 19});
  });
  Line(out, {{.x = 4, .y = 15}, {.x = 17, .y = 15}});
  for (float const x : {7.0f, 10.0f, 13.0f})
    Line(out, {{.x = x, .y = 15}, {.x = x, .y = 18}}, 1.0f);
  Line(out, {{.x = 6, .y = 19}, {.x = 6, .y = 23}});
  Line(out, {{.x = 16, .y = 19}, {.x = 17, .y = 23}});
}

// Records the strokes of one preset icon, in its 24 x 24 grid.
Shapes Build(EqIcon icon) {
  Shapes out;
  switch (icon) {
    case EqIcon::Flat:
      Line(out, {{.x = 2, .y = 12}, {.x = 22, .y = 12}});
      for (float const x : {6.0f, 12.0f, 18.0f})
        Dot(out, x, 12, 2);
      break;
    case EqIcon::Bass:
      Box(out, Rect{.x = 3, .y = 1, .w = 18, .h = 22}, 2);
      Circle(out, 12, 14, 6);
      Circle(out, 12, 14, 2.3f, 1.3f);
      Dot(out, 12, 5, 1.2f);
      break;
    case EqIcon::Treble:
      Box(out, Rect{.x = 3, .y = 1, .w = 18, .h = 22}, 2);
      Circle(out, 12, 8, 4.5f);
      Circle(out, 12, 8, 1.3f, 1.1f);
      Line(out, {{.x = 6, .y = 17}, {.x = 9, .y = 19}, {.x = 15, .y = 19}, {.x = 18, .y = 17}},
           1.3f);
      break;
    case EqIcon::Rock:
      Guitar(out);
      break;
    case EqIcon::Pop:
      HandheldMic(out);
      break;
    case EqIcon::Electronic:
      Box(out, Rect{.x = 1, .y = 4, .w = 22, .h = 16}, 2);
      Line(out, {{.x = 2, .y = 11}, {.x = 22, .y = 11}}, 1.3f);
      for (float const x : {6.0f, 10.0f, 14.0f, 18.0f})
        Line(out, {{.x = x, .y = 12}, {.x = x, .y = 19}}, 1.1f);
      for (float const x : {5.0f, 10.0f, 15.0f})
        Dot(out, x, 7.5f, 1);
      break;
    case EqIcon::Classical:
      Piano(out);
      break;
    default:
      break;
  }
  return out;
}
}  // namespace

EqPresetButton::EqPresetButton(EqIcon icon, std::function<void()> click)
    : IconButton(icon == EqIcon::Custom ? L"\xE9E9" : L"\xE720", 18.0f, 40.0f, std::move(click),
                 false, L"Segoe Fluent Icons"),
      m_icon(icon) {
  setActiveCircle(true);
  setStablePress();
  animateActiveColor();
}

void EqPresetButton::paintGlyph(Painter& painter, Rect rect, Color ink) {
  if (m_icon == EqIcon::Vocal || m_icon == EqIcon::Custom) {  // a font glyph
    IconButton::paintGlyph(painter, rect, ink);
    return;
  }
  if (!m_built) {  // the outlines never change: build them on the first paint only
    m_built = true;
    m_shapes = Build(m_icon);
  }
  if (ink.r != m_ink.r || ink.g != m_ink.g || ink.b != m_ink.b || ink.a != m_ink.a) {
    m_ink = ink;
    m_cache.touch();  // the saved picture has the old colour
  }
  float const size = std::min(22.0f, std::min(rect.w, rect.h) - 6);
  float const pad = 1;  // strokes at the edge of the grid reach a little outside it
  painter.save();
  painter.translate((rect.w - size) / 2 - pad, (rect.h - size) / 2 - pad);
  // Direct2D redraws these strokes from their outlines every frame, which is slow, so the icon is
  // saved as a picture while it keeps the same colour and size.
  m_cache.paint(painter, Size{.w = size + 2 * pad, .h = size + 2 * pad}, true, [&](Painter& q) {
    q.translate(pad, pad);
    q.scale(size / 24.0f, size / 24.0f, 0, 0);
    drawShapes(q, ink);
  });
  painter.restore();
}

void EqPresetButton::drawShapes(Painter& p, Color ink) const {
  for (EqShape const& s : m_shapes) {
    switch (s.kind) {
      case EqShape::Kind::Path:
        p.strokeGeometry(s.path.Get(), nullptr, 1, 0, 0, s.width, ink);
        break;
      case EqShape::Kind::Circle:
        p.strokeCircle(s.centre, s.radius, s.width, nullptr, ink, 0);
        break;
      case EqShape::Kind::Dot:
        p.fillEllipse(s.centre, s.radius, s.radius, ink);
        break;
      case EqShape::Kind::Box:
        p.strokeRound(s.box, s.radius, s.width, ink);
        break;
    }
  }
}
}  // namespace cr
