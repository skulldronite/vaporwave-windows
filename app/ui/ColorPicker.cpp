#include "ui/Panels.h"

#include <algorithm>

namespace cr {
// colour picker
ColorPicker::ColorPicker() {
  a11y.role = Role::Slider;
  a11y.name = L"Colour";
}
void ColorPicker::paint(Painter& p) {
  float const w = m_bounds.w;
  Rect const sq{.x = 0, .y = 0, .w = w, .h = kSquare};
  Color const hc = FromHsv(hue, 1, 1);
  p.fillRound(sq, 12, hc);
  p.gradient(sq, 12,
             {{.position = 0.0f, .color = Color{.r = 1, .g = 1, .b = 1, .a = 1}},
              {.position = 1.0f, .color = Color{.r = 1, .g = 1, .b = 1, .a = 0}}},
             Point{.x = 0, .y = 0}, Point{.x = 1, .y = 0});
  p.gradient(sq, 12,
             {{.position = 0.0f, .color = Color{.r = 0, .g = 0, .b = 0, .a = 0}},
              {.position = 1.0f, .color = Color{.r = 0, .g = 0, .b = 0, .a = 1}}},
             Point{.x = 0, .y = 0}, Point{.x = 0, .y = 1});
  Point const tp{.x = std::clamp(sat * w, 11.0f, w - 11),
                 .y = std::clamp((1 - val) * kSquare, 11.0f, kSquare - 11)};
  p.fillEllipse(tp, 11, 11, Color{.r = 1, .g = 1, .b = 1, .a = 1});
  p.fillEllipse(tp, 8, 8, FromHsv(hue, sat, val));
  float const sy = kSquare + 12;
  Rect const strip{.x = 0, .y = sy + (kStrip - 14) / 2, .w = w, .h = 14};
  std::vector<GradientStop> stops;
  stops.reserve(7);
  for (int i = 0; i <= 6; ++i) {
    const auto step = static_cast<float>(i);
    stops.push_back(
        GradientStop{.position = step / 6.0f, .color = FromHsv(step * 60.0f, 0.65f, 0.95f)});
  }
  p.gradient(strip, 7, stops, Point{.x = 0, .y = 0}, Point{.x = 1, .y = 0});
  float const x = 13 + (w - 26) * (hue / 359.0f);
  p.fillEllipse(Point{.x = x, .y = sy + kStrip / 2}, 13, 13, Color{.r = 1, .g = 1, .b = 1, .a = 1});
  p.fillEllipse(Point{.x = x, .y = sy + kStrip / 2}, 10, 10, FromHsv(hue, 0.65f, 0.85f));
}
void ColorPicker::drag(Point pos, bool final) {
  float const w = std::max(1.0f, m_bounds.w);
  if (m_mode == 1) {
    sat = std::clamp(pos.x / w, 0.0f, 1.0f);
    val = 1 - std::clamp(pos.y / kSquare, 0.0f, 1.0f);
  } else if (m_mode == 2) {
    hue = std::clamp((pos.x - 13) / std::max(1.0f, w - 26), 0.0f, 1.0f) * 359.0f;
  }
  invalidate();
  if (onChange) onChange(hue, sat, val, final);
}
bool ColorPicker::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Down && e.button == 1) {
    m_mode = e.pos.y < kSquare + 6 ? 1 : 2;
    H()->capture(this);
    drag(e.pos, false);
    return true;
  }
  if (e.type == PointerEvent::Move && (m_mode != 0)) {
    drag(e.pos, false);
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && (m_mode != 0)) {
    drag(e.pos, true);
    m_mode = 0;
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
