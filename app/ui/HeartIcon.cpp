// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Controls.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cr {

void IconButton::setHeartState(bool enabled, bool animate) {
  bool const changed = !m_heartOn || enabled != m_active;
  m_heartOn = true;
  setActive(enabled);
  if (!changed) return;
  if (animate) {
    m_heartFill.animateTo(enabled ? 1.0f : 0.0f, enabled ? 260.0f : 220.0f);
    m_heartPulse.set(0);
    m_heartPulse.animateTo(1, enabled ? 620.0f : 300.0f, EaseLinear);
  } else {
    m_heartFill.set(enabled ? 1.0f : 0.0f);
    m_heartPulse.set(1);
  }
  invalidate();
}

void IconButton::paintHeart(Painter& p, Rect r, Color ink) {
  if (m_heartShape == nullptr) {
    ComPtr<ID2D1Factory> factory;
    p.dc()->GetFactory(&factory);
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(&m_heartShape)) || FAILED(m_heartShape->Open(&sink)))
      return;
    sink->BeginFigure(D2D1::Point2F(12, 21), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddBezier(
        D2D1::BezierSegment({.x = 9, .y = 18}, {.x = 2.5f, .y = 13.7f}, {.x = 2.5f, .y = 8.3f}));
    sink->AddBezier(
        D2D1::BezierSegment({.x = 2.5f, .y = 2.6f}, {.x = 9, .y = 1.8f}, {.x = 12, .y = 6.5f}));
    sink->AddBezier(D2D1::BezierSegment({.x = 15, .y = 1.8f}, {.x = 21.5f, .y = 2.6f},
                                        {.x = 21.5f, .y = 8.3f}));
    sink->AddBezier(
        D2D1::BezierSegment({.x = 21.5f, .y = 13.7f}, {.x = 15, .y = 18}, {.x = 12, .y = 21}));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (FAILED(sink->Close())) {
      m_heartShape.Reset();
      return;
    }
  }
  float const u = m_heartPulse.value();
  float const fill = m_heartFill.value();
  float const pi = std::numbers::pi_v<float>;
  float beat = -0.13f * std::sin(u * pi);
  if (m_active)
    beat = u < 0.16f ? -0.12f * std::sin(u / 0.16f * pi)
                     : 0.24f * std::sin((u - 0.16f) / 0.84f * 2.5f * pi) * (1 - u);
  p.save();
  p.pushClip(r);
  p.translate((r.w - m_icon) / 2, (r.h - m_icon) / 2);
  p.scale(m_icon / 24, m_icon / 24, 0, 0);
  // Stagger a compact confetti burst. No particle escapes the button or repeats at rest.
  if (m_active && u > 0.16f && u < 0.94f) {
    for (int i = 0; i < 8; ++i) {
      float const delay = 0.16f + static_cast<float>(i % 3) * 0.035f;
      float const t = (u - delay) / 0.66f;
      if (t <= 0 || t >= 1) continue;
      float const angle = static_cast<float>(i) * pi / 4 - pi / 8;
      float const radius = 10.5f + 5 * (1 - (1 - t) * (1 - t));
      Point const at{.x = 12 + std::cos(angle) * radius,
                     .y = 11 + std::sin(angle) * radius + 2 * t * t};
      float const size = 1.05f * std::sin(pi * t);
      Color const color = WithAlpha(ink, ink.a * (1 - t));
      if (i % 2 == 0) {
        p.save();
        p.rotate(45 + 90 * t, at.x, at.y);
        p.fillRect({.x = at.x - size, .y = at.y - size, .w = 2 * size, .h = 2 * size}, color);
        p.restore();
      } else {
        p.fillEllipse(at, size, size, color);
      }
    }
  }
  p.rotate(m_active ? 5 * std::sin(2 * pi * u) * (1 - u) : 0, 12, 12);
  p.scale(1 + beat, 1 + beat, 12, 12);
  p.strokeGeometry(m_heartShape.Get(), nullptr, 1, 0, 0, 1.8f, ink);
  if (fill > 0) {
    p.pushClip({.x = 1, .y = 22 * (1 - fill), .w = 22, .h = 24 * fill});
    p.fillGeometry(m_heartShape.Get(), ink);
    p.popClip();
  }
  p.popClip();
  p.restore();
}

}  // namespace cr
