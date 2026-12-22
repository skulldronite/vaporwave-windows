// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Panels.h"
#include "util/I18n.h"

#include <algorithm>

namespace cr {
// colour picker
ColorPicker::ColorPicker() {
  a11y.role = Role::Slider;
  a11y.name = Tr(L"Colour");
}
void ColorPicker::paint(Painter& p) {
  float const w = m_bounds.w;
  Rect const strip{.x = 0, .y = (kStrip - 14) / 2, .w = w, .h = 14};
  std::vector<GradientStop> stops;
  stops.reserve(12);
  for (int i = 0; i <= 11; ++i) {
    const auto step = static_cast<float>(i);
    stops.push_back(
        GradientStop{.position = step / 11.0f, .color = FromHsv(step * 30.0f, kSat, kVal)});
  }
  p.gradient(strip, 7, stops, Point{.x = 13 / std::max(27.0f, w), .y = 0},
             Point{.x = 1 - 13 / std::max(27.0f, w), .y = 0});
  float const x = 13 + (w - 26) * (std::min(hue, 330.0f) / 330.0f);
  p.fillEllipse(Point{.x = x, .y = kStrip / 2}, 13, 13, Color{.r = 1, .g = 1, .b = 1, .a = 1});
  p.fillEllipse(Point{.x = x, .y = kStrip / 2}, 10, 10, FromHsv(hue, kSat, kVal));
}
void ColorPicker::drag(Point pos, bool final) {
  float const w = std::max(1.0f, m_bounds.w);
  hue = std::clamp((pos.x - 13) / std::max(1.0f, w - 26), 0.0f, 1.0f) * 330.0f;
  sat = kSat;
  val = kVal;
  invalidate();
  if (onChange) onChange(hue, sat, val, final);
}
bool ColorPicker::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Down && e.button == 1) {
    m_dragging = true;
    H()->capture(this);
    drag(e.pos, false);
    return true;
  }
  if (e.type == PointerEvent::Move && m_dragging) {
    drag(e.pos, false);
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && m_dragging) {
    drag(e.pos, true);
    m_dragging = false;
    H()->capture(nullptr);
    return true;
  }
  return false;
}

ColorDot::ColorDot(Color c, float size, std::function<void()> click)
    : onClick(std::move(click)), m_c(c), m_size(size) {
  if (onClick) {
    focusable = true;
    a11y.role = Role::Button;
  }
}
void ColorDot::paint(Painter& p) {
  float const r = m_size / 2;
  p.fillEllipse(Point{.x = r, .y = r}, r, r, Pal().outlineVar);
  p.fillEllipse(Point{.x = r, .y = r}, r - 1.5f, r - 1.5f, m_c);
}
bool ColorDot::pointer(const PointerEvent& e) {
  if (!onClick) return false;
  if (e.type == PointerEvent::Down && e.button == 1) return true;
  if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
    onClick();
    return true;
  }
  return false;
}

}  // namespace cr
