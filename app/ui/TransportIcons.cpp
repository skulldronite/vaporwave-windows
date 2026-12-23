// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Native transport paths: the arrows move, rather than spinning a font glyph.
#include "ui/Controls.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cr {
namespace {
Point Loop(float phase) {
  // Two level lanes and square returns, centred on the 24-unit grid.
  constexpr Point corners[] = {{.x = 18, .y = 5},  {.x = 21, .y = 5}, {.x = 21, .y = 19},
                               {.x = 18, .y = 19}, {.x = 6, .y = 19}, {.x = 3, .y = 19},
                               {.x = 3, .y = 5},   {.x = 6, .y = 5},  {.x = 18, .y = 5}};
  constexpr float lengths[] = {3, 14, 3, 12, 3, 14, 3, 12};
  // Resting tips align with the opposite return, rather than stopping three units inward.
  phase += 3.0f / 64.0f;
  float distance = (phase - std::floor(phase)) * 64.0f;
  for (size_t i = 0; i < 8; ++i) {
    if (distance <= lengths[i]) {
      float const t = distance / lengths[i];
      return {.x = corners[i].x + (corners[i + 1].x - corners[i].x) * t,
              .y = corners[i].y + (corners[i + 1].y - corners[i].y) * t};
    }
    distance -= lengths[i];
  }
  return corners[0];
}

void Stroke(Painter& p, const std::vector<Point>& points, float width, Color ink,
            bool sharp = false) {
  if (points.size() < 2) return;
  ComPtr<ID2D1Factory> factory;
  p.dc()->GetFactory(&factory);
  ComPtr<ID2D1PathGeometry> geometry;
  ComPtr<ID2D1GeometrySink> sink;
  if (FAILED(factory->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink))) return;
  sink->BeginFigure(D2D1::Point2F(points[0].x, points[0].y), D2D1_FIGURE_BEGIN_HOLLOW);
  for (size_t i = 1; i < points.size(); ++i)
    sink->AddLine(D2D1::Point2F(points[i].x, points[i].y));
  sink->EndFigure(D2D1_FIGURE_END_OPEN);
  if (FAILED(sink->Close())) return;
  ComPtr<ID2D1StrokeStyle> style;
  auto props = D2D1::StrokeStyleProperties();
  props.startCap = props.endCap = sharp ? D2D1_CAP_STYLE_FLAT : D2D1_CAP_STYLE_ROUND;
  props.lineJoin = sharp ? D2D1_LINE_JOIN_MITER : D2D1_LINE_JOIN_ROUND;
  factory->CreateStrokeStyle(props, nullptr, 0, &style);
  p.strokeGeometry(geometry.Get(), style.Get(), 1, 0, 0, width, ink);
}

// The arrow head at `tip`, pointing along `tangent`; empty when there is no direction.
std::vector<Point> HeadPoints(Point tip, Point tangent) {
  float const length = std::hypot(tangent.x, tangent.y);
  if (length < 0.001f) return {};
  float const dx = tangent.x / length, dy = tangent.y / length;
  return {{.x = tip.x - dx * 3 - dy * 2.4f, .y = tip.y - dy * 3 + dx * 2.4f},
          tip,
          {.x = tip.x - dx * 3 + dy * 2.4f, .y = tip.y - dy * 3 - dx * 2.4f}};
}
}  // namespace

void IconButton::setShuffleState(bool enabled, bool animate) {
  m_transport = 1;
  setNoShrink();
  setActive(enabled);
  if (animate) {
    m_transportT.set(0);
    m_transportT.animateTo(1, 600, EaseLinear);
  } else {
    m_transportT.set(1);
  }
  invalidate();
}

void IconButton::setRepeatState(int mode, bool animate) {
  m_transport = 2;
  setNoShrink();
  m_previousRepeat = m_repeatMode;
  m_repeatMode = mode;
  setActive(mode != 0);
  auto name = mode == 1 ? Tr(L"Repeat all") : Tr(L"Repeat one");
  if (mode == 0) name = Tr(L"Repeat off");
  a11y.name = name;
  tooltip = a11y.name;
  if (animate) {
    m_transportT.set(0);
    m_transportT.animateTo(1, 600, EaseLinear);
  } else {
    m_transportT.set(1);
  }
  invalidate();
}

void IconButton::paintTransport(Painter& p, Rect r, Color ink) {
  // Repeat retains its20fps poses; the shuffle highlight follows the display frame rate.
  float const raw = m_transportT.value();
  float const steps = m_transport == 1 ? 14.0f : 12.0f;
  float const u = raw >= 1 ? 1 : std::floor(raw * steps) / steps;
  float const scale = m_icon / 24;
  p.save();
  p.translate((r.w - m_icon) / 2, (r.h - m_icon) / 2);
  p.scale(scale, scale, 0, 0);
  if (m_transport == 2) {
    p.translate(1, 0);
    p.scale(22.0f / 24.0f, 1, 0, 0);
  }
  if (m_transport == 1) {
    // Reference silhouette: two straight diagonals and open, right-angle arrowheads.
    // Break the lower lane at the crossing so both directions remain easy to read.
    float const progress = EaseFastOutSlowIn(raw);
    for (int lane = 0; lane < 2; ++lane) {
      float const start = lane == 0 ? 6.0f : 18.0f;
      float const end = 24 - start;
      std::vector<Point> path, highlight;
      Color const base = WithAlpha(ink, ink.a * (raw < 1 ? 0.45f : 1.0f));
      for (int i = 0; i <= 48; ++i) {
        float const t = static_cast<float>(i) / 48;
        float const y = start + (end - start) * t;
        Point const point{.x = 6.0f + 12.0f * t, .y = y};
        if (lane == 1 && std::abs(t - 0.5f) < 0.08f) {
          Stroke(p, path, 1.8f, base);
          path.clear();
        } else {
          path.push_back(point);
        }
        if (raw < 1 && t >= progress - 0.28f && t <= progress &&
            (lane != 1 || std::abs(t - 0.5f) >= 0.08f))
          highlight.push_back(point);
      }
      Stroke(p, path, 1.8f, base);
      Stroke(p, highlight, 2.3f, ink);
      Stroke(p,
             {{.x = 14, .y = end},
              {.x = 18, .y = end},
              {.x = 18, .y = end + (lane == 0 ? -4.0f : 4.0f)}},
             1.8f, raw < 1 && progress < 0.8f ? base : ink);
    }
  } else {
    float const direction = m_repeatMode == 0 ? -1.0f : 1.0f;
    float const travel = u < 1 ? direction * u : 0;
    for (int half = 0; half < 2; ++half) {
      float const tipPhase = static_cast<float>(half) * 0.5f + travel;
      std::vector<Point> path;
      for (int i = 0; i <= 36; ++i)
        path.push_back(Loop(tipPhase - 0.38f + 0.38f * static_cast<float>(i) / 36));
      Stroke(p, path, 1.7f, ink, true);
      Point const tip = Loop(tipPhase), before = Loop(tipPhase - 0.006f);
      Stroke(p, HeadPoints(tip, {.x = tip.x - before.x, .y = tip.y - before.y}), 1.7f, ink, true);
    }
    float number = m_previousRepeat == 2 ? 1 - std::min(1.0f, u * 3) : 0;
    if (m_repeatMode == 2) number = std::clamp((u - 0.55f) / 0.45f, 0.0f, 1.0f);
    if (number > 0) {
      TextStyle style;
      style.size = 8;
      style.weight = 750;
      style.trim = false;
      style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
      auto const text = p.text().layout(L"1", style, 8, 12);
      DWRITE_TEXT_METRICS metrics{};
      text->GetMetrics(&metrics);
      p.drawText(text.Get(), Point{.x = 8, .y = 12 - metrics.height / 2 + (1 - number)},
                 WithAlpha(ink, ink.a * number));
    }
  }
  p.restore();
}
}  // namespace cr
