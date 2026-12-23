// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/PresetButton.h"

#include "ui/AccentRoles.h"

#include <algorithm>
#include <cmath>

namespace cr {

PresetButton::PresetButton(std::wstring label, std::function<void()> click)
    : m_label(std::move(label)), m_click(std::move(click)) {
  focusable = true;
  a11y.role = Role::Button;
  a11y.name = m_label;
}

void PresetButton::setActive(bool active) {
  if (active == m_active) return;
  m_active = active;
  m_chosen.animateTo(active ? 1.0f : 0.0f, 160);
  invalidate();
}

void PresetButton::setCompact(bool compact) {
  if (compact == m_compact) return;
  m_compact = compact;
  invalidateLayout();
}

void PresetButton::setDot(Color c) {
  if (c.r == m_dot.r && c.g == m_dot.g && c.b == m_dot.b) return;
  m_dot = c;
  invalidate();
}

Size PresetButton::measure(Size avail) {
  return Size{.w = std::min(avail.w, 84.0f), .h = m_compact ? 32.0f : 40.0f};
}

void PresetButton::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  float const radius = m_compact ? 10.0f : 12.0f;
  float const hot = m_hover.value(), pressed = m_press.value(), chosen = m_chosen.value();
  Color const tint =
      pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1};
  Color const base = Mix(pal.high, tint, 0.07f + 0.06f * hot + 0.07f * pressed);
  Color const selectedSurface = Mix(base, pal.primarySoft, pal.primarySoft.a);
  Color const selectedInk =
      pal.highContrast ? pal.onPrimary : ReadableAccentInk(pal.primary, selectedSurface);
  p.fillRound(r, radius, WithAlpha(tint, 0.07f + 0.06f * hot + 0.07f * pressed));
  if (chosen > 0.0f) {
    p.fillRound(r, radius, WithAlpha(pal.primarySoft, pal.primarySoft.a * chosen));
    if (pal.highContrast) p.fillRound(r, radius, WithAlpha(pal.primary, chosen));
    p.strokeRound(r, radius, 1.5f, WithAlpha(selectedInk, chosen));
  }
  if (m_kbFocus)
    p.strokeRound(Rect{.x = -3, .y = -3, .w = r.w + 6, .h = r.h + 6}, radius + 3, 2, pal.primary);
  TextStyle style;
  style.size = m_compact ? 12.0f : 13.5f;
  style.weight = m_active ? 650 : inactiveWeight;
  Color const ink = Mix(pal.text, selectedInk, chosen);
  if (m_dot.r >= 0) {  // [dot] label, together in the middle
    constexpr float kDot = 14, kGap = 8;
    style.align = DWRITE_TEXT_ALIGNMENT_LEADING;
    auto const layout = p.text().layout(m_label, style, std::max(1.0f, r.w - 8 - kDot - kGap));
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    float const x = std::max(6.0f, (r.w - (kDot + kGap + tm.width)) / 2);
    p.fillEllipse(Point{.x = x + kDot / 2, .y = r.h / 2}, kDot / 2 + 1.5f, kDot / 2 + 1.5f,
                  WithAlpha(tint, 0.25f));
    p.fillEllipse(Point{.x = x + kDot / 2, .y = r.h / 2}, kDot / 2, kDot / 2, m_dot);
    p.drawText(layout.Get(), Point{.x = x + kDot + kGap, .y = (r.h - tm.height) / 2}, ink);
    return;
  }
  style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  auto const layout = p.text().layout(m_label, style, std::max(1.0f, r.w - 8));
  DWRITE_TEXT_METRICS tm{};
  layout->GetMetrics(&tm);
  p.drawText(layout.Get(), Point{.x = 4, .y = (r.h - tm.height) / 2}, ink);
}

void PresetButton::hover(bool on) {
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}

bool PresetButton::pointer(const PointerEvent& e) {
  if (e.button != 1) return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  if (e.type == PointerEvent::Down) {
    m_down = true;
    m_press.animateTo(1, 80);
    H()->capture(this);
    H()->setFocus(this);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && m_down) {
    m_down = false;
    m_press.animateTo(0, 160);
    H()->capture(nullptr);
    invalidate();
    if (localBounds().contains(e.pos)) fire();
    return true;
  }
  return false;
}

bool PresetButton::key(const KeyEvent& e) {
  if (e.vk != VK_SPACE && e.vk != VK_RETURN) return false;
  fire();
  return true;
}

void PresetButton::focusChanged(bool focused) {
  m_kbFocus = focused && H()->focusVisible();
  invalidate();
}

void PresetRow::arrange(Rect r) {
  m_bounds = r;
  auto const count =
      static_cast<int>(std::ranges::count_if(m_kids, [](auto const& kid) { return kid->visible; }));
  if (count == 0) return;
  float const each = (r.w - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
  float x = 0;
  for (auto const& kid : m_kids) {
    if (!kid->visible) continue;
    kid->arrange(Rect{.x = x, .y = 0, .w = each, .h = r.h});
    x += each + gap;
  }
}

}  // namespace cr
