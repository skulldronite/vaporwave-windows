// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/PathGeometry.h"
#include "ui/TextInput.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cr {
namespace {
void Stroke(Painter& painter, const std::vector<Point>& path, float thickness, Color ink) {
  if (path.size() < 2) return;
  auto const geometry = MakePolyPath(path, false);
  auto const style = MakeRoundStroke();
  painter.strokeGeometry(geometry.Get(), style.Get(), 1, 0, 0, thickness, ink);
}

// One half of a rounded outline, from top centre around an end to bottom centre.
std::vector<Point> Outline(Rect r, float radius, float fraction, bool left) {
  std::vector<Point> full{{.x = r.w / 2, .y = 1}, {.x = r.w - radius, .y = 1}};
  for (int corner = 0; corner < 2; ++corner) {
    float const cy = corner == 0 ? radius : r.h - radius;
    for (int i = 0; i <= 12; ++i) {
      float const angle =
          (-90.0f + 90.0f * static_cast<float>(corner) + 90.0f * static_cast<float>(i) / 12) *
          std::numbers::pi_v<float> / 180;
      full.push_back({.x = r.w - radius + (radius - 1) * std::cos(angle),
                      .y = cy + (radius - 1) * std::sin(angle)});
    }
  }
  full.push_back({.x = r.w / 2, .y = r.h - 1});
  float length = 0;
  for (size_t i = 1; i < full.size(); ++i)
    length += std::hypot(full[i].x - full[i - 1].x, full[i].y - full[i - 1].y);
  float remaining = length * fraction;
  std::vector<Point> path{full.front()};
  for (size_t i = 1; i < full.size() && remaining > 0; ++i) {
    Point const a = full[i - 1], b = full[i];
    float const segment = std::hypot(b.x - a.x, b.y - a.y);
    float const t = segment > 0 ? std::min(1.0f, remaining / segment) : 1;
    path.push_back({.x = a.x + (b.x - a.x) * t, .y = a.y + (b.y - a.y) * t});
    remaining -= segment;
  }
  if (left)
    for (auto& point : path)
      point.x = r.w - point.x;
  return path;
}
}  // namespace

void TextInput::paintChrome(Painter& p) {
  Palette const& palette = Pal();
  Rect const box = localBounds();
  float const focus = m_focusA.value(), hoverAmount = m_hover.value();
  float const radius = searchStyle ? 10.0f : box.h / 2;
  p.fillRound(box, radius, Mix(palette.high, palette.highest, std::max(hoverAmount * 0.6f, focus)));
  if (searchStyle) {
    p.strokeRound(box.inflated(-0.5f), radius, 1, WithAlpha(palette.outlineVar, 0.7f));
    if (focus > 0) {
      Stroke(p, Outline(box, radius, focus, false), 1.6f, palette.primary);
      Stroke(p, Outline(box, radius, focus, true), 1.6f, palette.primary);
    }
  } else {
    p.strokeRound(box, radius, 1 + focus,
                  Mix(WithAlpha(palette.outlineVar, 0.9f), palette.primary, focus));
  }
  if (searchIcon) {
    std::vector<Point> circle;
    float const cx = searchStyle ? 18.0f : 23.0f, cy = box.h / 2 - 1;
    for (int i = 0; i <= 24; ++i) {
      float const a = static_cast<float>(i) / 24 * 2 * std::numbers::pi_v<float>;
      circle.push_back({.x = cx + 4.5f * std::cos(a), .y = cy + 4.5f * std::sin(a)});
    }
    Color const ink = Mix(palette.textDim, palette.primary, focus * 0.65f);
    Stroke(p, circle, 1.3f, ink);
    Stroke(p, {{.x = cx + 3.2f, .y = cy + 3.2f}, {.x = cx + 6.4f, .y = cy + 6.4f}}, 1.3f, ink);
  }
  if ((m_edit != nullptr) && (m_focusA.moving() || m_hover.moving()))
    InvalidateRect(m_edit, nullptr, FALSE);
}
}  // namespace cr
