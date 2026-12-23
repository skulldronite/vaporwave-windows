// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Controls.h"

#include "util/I18n.h"

namespace cr {

// Switch
Switch::Switch(bool on) : m_on(on), m_t(on ? 1.0f : 0.0f) {
  focusable = true;
  a11y.role = Role::CheckBox;
  a11y.name = Tr(L"Switch");
}
void Switch::set(bool on, bool animate) {
  m_on = on;
  if (animate)
    m_t.animateTo(on ? 1.0f : 0.0f, 160);
  else
    m_t.set(on ? 1.0f : 0.0f);
  invalidate();
}
void Switch::toggle() {
  if (!a11y.enabled) return;
  set(!m_on);
  if (onChange) onChange(m_on);
}
void Switch::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  const float t = m_t.value(), hv = m_hover.value();
  Color const off = WithAlpha(pal.text, 0.22f);
  p.fillRound(r, r.h / 2, Mix(off, pal.primary, t));
  if (t < 0.99f) p.strokeRound(r, r.h / 2, 1.5f, WithAlpha(pal.outline, 0.9f * (1 - t)));
  float const rad = 7.0f + 2.0f * t + 1.0f * hv;
  float const x = r.h / 2 + (r.w - r.h) * t;
  p.fillEllipse(Point{.x = x, .y = r.h / 2}, rad, rad, Mix(pal.outline, pal.onPrimary, t));
  if (m_kbFocus)
    p.strokeRound(Rect{.x = -3, .y = -3, .w = r.w + 6, .h = r.h + 6}, r.h / 2 + 3, 2, pal.primary);
}
bool Switch::pointer(const PointerEvent& e) {
  if (!a11y.enabled) return false;
  if (e.type == PointerEvent::Down && e.button == 1) {
    H()->setFocus(this);
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
    toggle();
    return true;
  }
  return false;
}
bool Switch::key(const KeyEvent& e) {
  if (!a11y.enabled) return false;
  if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
    toggle();
    return true;
  }
  return false;
}
void Switch::focusChanged(bool f) {
  m_kbFocus = f && a11y.enabled && H()->focusVisible();
  invalidate();
}
void Switch::hover(bool on) {
  on = on && a11y.enabled;
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}

}  // namespace cr
