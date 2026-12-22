// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Controls.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>

namespace cr {

// Slider
Slider::Slider() {
  focusable = true;
  height = 24;
  a11y.role = Role::Slider;
  a11y.name = Tr(L"Slider");
}
void Slider::setEnabled(bool on) {
  if (a11y.enabled == on) return;
  a11y.enabled = on;
  if (!on) {
    cancelClickAnimation();
    if (m_drag && H() != nullptr) H()->capture(nullptr);
    m_drag = false;
    m_kbFocus = false;
    m_over = false;
    m_hover.set(0);
    m_thumb.set(0);
    if (H() != nullptr && H()->focus() == this) H()->setFocus(nullptr);
  }
  invalidate();
}
void Slider::setValue(float v) {
  if (!std::isfinite(v)) return;
  v = std::clamp(v, 0.0f, 1.0f);
  if (v == m_value && !m_display.moving()) return;
  m_display.set(v);
  m_value = v;
  invalidate();
}
void Slider::animateValue(float v, float milliseconds) {
  if (!std::isfinite(v)) return;
  float const previous = displayedValue();
  if (std::abs(v - m_value) < 1e-7f && m_display.moving()) return;
  cancelClickAnimation();
  m_display.set(previous);
  m_value = std::clamp(v, 0.0f, 1.0f);
  m_display.animateTo(m_value, milliseconds);
  invalidate();
}
float Slider::displayedValue() const {
  return std::clamp(m_display.value() + m_clickOffset.value(), 0.0f, 1.0f);
}
void Slider::cancelClickAnimation() {
  m_clickOffset.set(0);
}
bool Slider::movesVisibly(float v) const {
  if (!std::isfinite(v) || v == m_value) return false;
  if (v <= 0.0f || v >= 1.0f) return true;
  float const pixel = 1.0f / std::max(1.0f, len() * H()->scale());
  return std::fabs(v - m_value) >= pixel;
}
void Slider::updateThumb() {
  float target = 0;
  if (a11y.enabled) {
    if (m_drag || m_kbFocus)
      target = 7.5f;
    else if (m_over)
      target = 4.0f;
  }
  if (m_thumb.target() != target) m_thumb.animateTo(target, m_drag ? 100.0f : 160.0f);
  invalidate();
}

void Slider::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  if (r.w <= 0 || r.h <= 0) return;
  float const hv = a11y.enabled ? m_hover.value() : 0.0f;
  float const th = std::min(4 + 2 * hv, vertical ? r.w : r.h);
  float const opacity = a11y.enabled ? 1.0f : 0.45f;
  Color const tint = fill.r < 0 ? pal.primary : fill;
  Color const ink = WithAlpha(tint, tint.a * opacity);
  Color const trackInk = WithAlpha(pal.text, 0.16f * opacity);
  bool const showFocus = a11y.enabled && m_kbFocus;
  float const radius = alwaysShowThumb ? std::max(7.0f, m_thumb.value()) : m_thumb.value();
  float const rad = a11y.enabled ? std::min(radius, std::min(r.w, r.h) / 2) : 0.0f;
  Color const thumbInk = pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = opacity} : ink;
  float const displayed = displayedValue();
  if (m_display.moving() || m_clickOffset.moving()) invalidate();
  Point center;
  if (vertical) {
    float const y = r.h * (1 - displayed);
    float const filled = r.h - y;
    p.fillRound(Rect{.x = (r.w - th) / 2, .y = 0, .w = th, .h = r.h}, th / 2, trackInk);
    if (filled > 0)
      p.fillRound(Rect{.x = (r.w - th) / 2, .y = y, .w = th, .h = filled}, std::min(th, filled) / 2,
                  ink);
    center = Point{.x = r.w / 2, .y = std::clamp(y, rad, r.h - rad)};
  } else {
    float const filled = r.w * displayed;
    p.fillRound(Rect{.x = 0, .y = (r.h - th) / 2, .w = r.w, .h = th}, th / 2, trackInk);
    if (filled > 0)
      p.fillRound(Rect{.x = 0, .y = (r.h - th) / 2, .w = filled, .h = th}, std::min(th, filled) / 2,
                  ink);
    center = Point{.x = std::clamp(filled, rad, r.w - rad), .y = r.h / 2};
  }
  if (rad > 0.01f) p.fillEllipse(center, rad, rad, thumbInk);
  if (showFocus)
    p.strokeRound(
        Rect{.x = center.x - rad - 3, .y = center.y - rad - 3, .w = 2 * rad + 6, .h = 2 * rad + 6},
        rad + 3, 2, pal.primary);
}
void Slider::setFromX(float x, bool final) {
  if (!a11y.enabled) return;
  float v = std::clamp(x / std::max(1.0f, len()), 0.0f, 1.0f);
  if (animateSteps) {
    if (step > 0) v = std::clamp(std::round(v / step) * step, 0.0f, 1.0f);
    animateValue(v, 100);
  } else setValue(v);
  if (onChange) onChange(v, final);
}
bool Slider::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Leave && m_drag) {
    m_drag = false;
    H()->capture(nullptr);
    updateThumb();
    if (onChange) onChange(m_value, true);
    return true;
  }
  if (!a11y.enabled)
    return e.type == PointerEvent::Down || e.type == PointerEvent::Up ||
           e.type == PointerEvent::Wheel;
  if (e.type == PointerEvent::Down && e.button == 1) {
    // Capture may dispatch window messages and advance frame time. Preserve what was visible.
    float const previous = displayedValue();
    m_drag = true;
    m_pointerMoved = false;
    m_over = localBounds().contains(e.pos);
    updateThumb();
    H()->capture(this);
    H()->setFocus(this);
    m_pressAxis = axis(e.pos);
    setFromX(m_pressAxis, false);
    if (animateClicks && !animateSteps) {
      m_clickOffset.set(previous - m_value);
      m_clickOffset.animateTo(0, 120);
    }
    return true;
  }
  if (e.type == PointerEvent::Move && m_drag) {
    if (animateClicks && !m_pointerMoved && std::abs(axis(e.pos) - m_pressAxis) < 2) return true;
    m_pointerMoved = true;
    cancelClickAnimation();
    setFromX(axis(e.pos), false);
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && m_drag) {
    m_drag = false;
    m_over = localBounds().contains(e.pos);
    updateThumb();
    H()->capture(nullptr);
    setFromX(axis(e.pos), true);
    return true;
  }
  if (e.type == PointerEvent::Wheel) {
    cancelClickAnimation();
    setFromX(len() * std::clamp(m_value + e.wheel * step, 0.0f, 1.0f), true);
    return true;
  }
  return false;
}
void Slider::hover(bool on) {
  on = on && a11y.enabled;
  m_over = on;
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  updateThumb();
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}
bool Slider::key(const KeyEvent& e) {
  if (!a11y.enabled) return false;
  if (e.vk == VK_LEFT || e.vk == VK_DOWN) {
    cancelClickAnimation();
    setFromX(len() * std::clamp(m_value - step, 0.0f, 1.0f), true);
    return true;
  }
  if (e.vk == VK_RIGHT || e.vk == VK_UP) {
    cancelClickAnimation();
    setFromX(len() * std::clamp(m_value + step, 0.0f, 1.0f), true);
    return true;
  }
  return false;
}
void Slider::focusChanged(bool f) {
  m_kbFocus = f && a11y.enabled && H()->focusVisible();
  updateThumb();
}

}  // namespace cr
