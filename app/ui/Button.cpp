// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Widget.h"
#include "ui/CardShuffle.h"

#include <algorithm>

namespace cr {

// Button
Button::Button(std::wstring label, std::function<void()> click, bool filled_)
    : onClick(std::move(click)), filled(filled_), m_label(std::move(label)) {
  focusable = true;
  a11y.role = Role::Button;
  a11y.name = m_label;
  style.weight = 600;
}
void Button::setLabel(std::wstring l) {
  m_label = std::move(l);
  a11y.name = m_label;
  invalidateLayout();
}
void Button::setEnabled(bool on) {
  if (a11y.enabled == on) return;
  a11y.enabled = on;
  if (!on) {
    if (H() != nullptr) {
      if (m_down) H()->capture(nullptr);
      if (H()->focus() == this) H()->setFocus(nullptr);
      if (m_isHover) H()->setCursor(IDC_ARROW);
    }
    m_down = m_isHover = m_kbFocus = m_shuffling = false;
    m_hover.set(0);
    m_press.set(0);
  }
  invalidate();
}
Size Button::measure(Size) {
  auto const m = H()->text().measure(m_label, style);
  return Size{.w = std::ceil(m.widthIncludingTrailingWhitespace) + 36 + (m_shuffle ? 37.0f : 0.0f),
              .h = 40};
}
void Button::paint(Painter& p) {
  bool const enabled = a11y.enabled;
  if (!enabled) p.pushOpacity(0.4f, localBounds().inflated(2));
  const Palette& pal = Pal();
  Rect const r = localBounds();
  float const rad = r.h / 2;
  const float hv = enabled ? m_hover.value() : 0.0f, pr = enabled ? m_press.value() : 0.0f;
  if (filled && !m_shuffle) {
    p.fillRound(r, rad, pal.primary);
    p.fillRound(r, rad, WithAlpha(pal.onPrimary, 0.10f * hv + 0.12f * pr));
  } else {
    p.fillRound(r, rad,
                WithAlpha(pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1}
                                   : Color{.r = 0, .g = 0, .b = 0, .a = 1},
                          0.07f + 0.07f * hv + 0.08f * pr));
  }
  if (enabled && m_kbFocus)
    p.strokeRound(Rect{.x = r.x - 3, .y = r.y - 3, .w = r.w + 6, .h = r.h + 6}, rad + 3, 2,
                  pal.primary);
  TextStyle s = style;
  s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  auto const l = p.text().layout(m_label, s, r.w - (m_shuffle ? 37.0f : 0.0f));
  DWRITE_TEXT_METRICS tm{};
  l->GetMetrics(&tm);
  Color const ink = filled && !m_shuffle ? pal.onPrimary : pal.text;
  p.drawText(l.Get(), Point{.x = m_shuffle ? 37.0f : 0.0f, .y = (r.h - tm.height) / 2}, ink);
  if (m_shuffle) {
    double const el = m_shuffling ? NowMs() - m_shuffleT0 : 0;
    float const turn = m_shuffling ? static_cast<float>(std::min(1.0, el / 350.0)) : 0;
    float const textW = std::ceil(tm.widthIncludingTrailingWhitespace);
    float const cx = m_label.empty() ? r.w / 2 : (r.w - (textW + 37.0f)) / 2 + 16;
    DrawCardShuffle(p, Point{.x = cx, .y = r.h / 2}, 34, turn, m_cardSuit, m_nextCardSuit);
    if (m_shuffling) {
      if (turn >= 1) {
        m_cardSuit = m_nextCardSuit;
        m_shuffling = false;
        auto const fn = onClick;
        H()->defer([fn] {
          if (fn) fn();
        });
      } else
        invalidate();
    }
  }
  if (!enabled) p.popOpacity();
}
void Button::hover(bool on) {
  on = on && a11y.enabled;
  m_isHover = on;
  m_hover.animateTo(on ? 1.0f : 0.0f, 120);
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}
bool Button::pointer(const PointerEvent& e) {
  if (!a11y.enabled) return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  if (e.button == 1 && e.type == PointerEvent::Down) {
    m_down = true;
    m_press.animateTo(1, 80);
    H()->capture(this);
    H()->setFocus(this);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && m_down) {
    m_down = false;
    m_press.animateTo(0, 160);
    H()->capture(nullptr);
    invalidate();
    if (localBounds().contains(e.pos)) fire();
    return true;
  }
  return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
}
bool Button::key(const KeyEvent& e) {
  if (!a11y.enabled) return false;
  if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
    m_kbFocus = true;
    m_press.animateTo(1, 60);
    fire();
    m_press.animateTo(0, 200);
    invalidate();
    return true;
  }
  return false;
}
void Button::focusChanged(bool f) {
  m_kbFocus = f && a11y.enabled && H()->focusVisible();
  invalidate();
}
void Button::fire() {
  if (!a11y.enabled || !onClick) return;
  if (m_shuffle) {
    if (!m_shuffling) {
      m_nextCardSuit = RandomCardSuit();
      m_shuffling = true;
      m_shuffleT0 = NowMs();
      invalidate();
    }
    return;
  }
  onClick();
}

}  // namespace cr
