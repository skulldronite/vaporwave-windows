// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/TouchKeyboard.h"
#include "ui/WindowInternal.h"
#include "ui/WindowNavigation.h"

#include <cmath>
#include <limits>

namespace cr {
using window_detail::NearestScroll;
using window_detail::VisibleTarget;
using window_detail::WindowRect;

namespace {
// The scroll view whose bar a finger at `dip` would grab, if any.
ScrollView* ScrollBarAt(Widget* top, Point dip) {
  for (auto* w = top; w != nullptr; w = w->parent())
    if (auto* scroll = dynamic_cast<ScrollView*>(w);
        (scroll != nullptr) && scroll->touchBarHit(w->toLocal(dip)))
      return scroll;
  return nullptr;
}
}  // namespace

Widget* Window::touchTarget(Point dip) {
  auto* exact = topWidgetAt(dip);
  if (exact == nullptr) return nullptr;
  // Prefer exact actionable hits. Expand only otherwise, bounded by clipping and 8 DIPs.
  for (auto const* w = exact; w != nullptr; w = w->parent())
    if (w->focusable || w->directTouch()) return exact;
  std::vector<Widget*> choices;
  Widget* const scope = m_popups.empty() ? m_root.get() : m_popups.back()->w.get();
  window_detail::CollectFocusable(scope, choices);
  Widget* closest = exact;
  float distance = 65;
  for (auto* w : choices) {
    if (!VisibleTarget(w)) continue;
    Rect const r = WindowRect(w);
    float const x = std::max({r.x - dip.x, 0.0f, dip.x - r.x - r.w});
    float const y = std::max({r.y - dip.y, 0.0f, dip.y - r.y - r.h});
    float const d = x * x + y * y;
    if (d < distance) {
      distance = d;
      closest = w;
    }
  }
  return closest;
}

void Window::cancelTouch() {
  if (m_touch.direct && (m_capture != nullptr)) {
    auto const captured = m_capture->shared_from_this();
    captured->pointer(PointerEvent{.type = PointerEvent::Leave, .touch = true});
    // An outside release clears all existing drag/press state without invoking a button.
    pointerEvent(PointerEvent::Up, {.x = -100000, .y = -100000}, 1, 0, true);
    capture(nullptr);
    setHover(nullptr);
  }
  m_touch = {};
  m_inertiaScroll.reset();
  m_touchVelocity = 0;
}

void Window::touchEvent(PointerEvent::Type type, Point pixels, bool cancelled) {
  // A finger does not rest over the window like a mouse, so frames must not keep hovering it.
  m_touchPointer = true;
  m_touchPixels = pixels;
  if (cancelled) {
    cancelTouch();
    return;
  }
  Point const dip{.x = pixels.x / scale(), .y = pixels.y / scale()};
  double const now = NowMs();
  if (type == PointerEvent::Down) {
    cancelTouch();
    m_kbFocus = m_controllerFocus = false;
    hideTip();
    setHover(nullptr);
    if (auto* bar = ScrollBarAt(topWidgetAt(dip), dip)) {  // dragging the bar scrolls the list
      bar->stopMotion();
      m_touch = {};
      m_touch.active = m_touch.direct = m_touch.bar = true;
      m_touch.start = m_touch.last = dip;
      m_touch.started = m_touch.lastTime = now;
      m_touch.target = m_touch.scroll = bar->shared_from_this();
      Rect const r = WindowRect(bar);
      m_touch.routed = {.x = r.x + r.w - 6, .y = dip.y};
      pointerEvent(type, {.x = m_touch.routed.x * scale(), .y = m_touch.routed.y * scale()}, 1, 0,
                   true);
      return;
    }
    Widget* target = touchTarget(dip);
    if (target == nullptr) {
      pointerEvent(type, pixels, 1, 0, true);
      return;
    }
    m_touch.active = true;
    m_touch.start = m_touch.last = dip;
    m_touch.started = m_touch.lastTime = now;
    m_touch.target = target->shared_from_this();
    if (auto* scroll = NearestScroll(target)) {
      scroll->stopMotion();
      m_touch.scroll = scroll->shared_from_this();
    }
    for (auto* owner = target; owner != nullptr; owner = owner->parent()) {
      if (dynamic_cast<ScrollView*>(owner) != nullptr) break;
      if (owner->directTouch()) {
        m_touch.direct = true;
        break;
      }
      if (owner->focusable) break;
    }
    Rect const r = WindowRect(target);
    m_touch.routed = {.x = std::clamp(dip.x, r.x + .1f, r.x + r.w - .1f),
                      .y = std::clamp(dip.y, r.y + .1f, r.y + r.h - .1f)};
    if (m_touch.direct)
      pointerEvent(type, {.x = m_touch.routed.x * scale(), .y = m_touch.routed.y * scale()}, 1, 0,
                   true);
    return;
  }
  if (!m_touch.active) return;
  if (m_touch.target.expired()) {
    cancelTouch();
    return;
  }
  auto const scroll = std::dynamic_pointer_cast<ScrollView>(m_touch.scroll.lock());
  if (type == PointerEvent::Move) {
    float const delta = dip.y - m_touch.last.y;
    float const distance = std::hypot(dip.x - m_touch.start.x, dip.y - m_touch.start.y);
    if (m_touch.direct)
      pointerEvent(type, pixels, 1, 0, true);
    else if (!m_touch.longPress && (m_touch.scrolling || distance > 9)) {
      m_touch.scrolling = true;  // a swipe can never turn back into a tap, even at a boundary
      if (scroll) {
        scroll->scrollTo(scroll->offset() - delta, false);
        float const velocity = -delta / static_cast<float>(std::max(1.0, now - m_touch.lastTime));
        m_touch.velocity = std::clamp(m_touch.velocity * .35f + velocity * .65f, -3.0f, 3.0f);
      }
    }
    m_touch.last = dip;
    m_touch.lastTime = now;
    return;
  }
  if (type == PointerEvent::Up) {
    auto const saved = m_touch;
    m_touch = {};
    if (saved.direct)
      pointerEvent(type, pixels, 1, 0, true);
    else if (saved.scrolling && scroll && now - saved.lastTime < 100) {
      m_inertiaScroll = scroll;
      m_touchVelocity = saved.velocity;
      m_inertiaTime = now;
      requestFrame();
    } else if (!saved.scrolling && !saved.longPress &&
               std::hypot(dip.x - saved.start.x, dip.y - saved.start.y) < 10) {
      auto const target = saved.target.lock();
      if (target && VisibleTarget(target.get())) {
        Point const at{.x = saved.routed.x * scale(), .y = saved.routed.y * scale()};
        pointerEvent(PointerEvent::Down, at, 1, 0, true);
        pointerEvent(PointerEvent::Up, at, 1, 0, true);
        for (auto* owner = target.get(); owner != nullptr; owner = owner->parent())
          if (dynamic_cast<TextInput*>(owner) != nullptr) {
            RequestTouchKeyboard(m_hwnd);
            break;
          }
      }
    }
    setHover(nullptr);
  }
}

void Window::tickTouch(double now) {
  if (m_touch.active && !m_touch.direct && !m_touch.scrolling && !m_touch.longPress &&
      now - m_touch.started >= 550) {
    m_touch.longPress = true;
    if (auto const target = m_touch.target.lock()) {
      KeyEvent const context{.vk = VK_APPS};
      bool used = false;
      for (auto* w = target.get(); (w != nullptr) && !used; w = w->parent())
        used = w->key(context);
      if (!used) {
        Point const at{.x = m_touch.start.x * scale(), .y = m_touch.start.y * scale()};
        pointerEvent(PointerEvent::Down, at, 2, 0, true);
        pointerEvent(PointerEvent::Up, at, 2, 0, true);
      }
    }
  }
  // Queue grip drags auto-scroll near viewport edges. Sliders never auto-scroll.
  if (m_touch.active && m_touch.direct && !m_touch.bar && (m_capture != nullptr) &&
      dynamic_cast<Slider*>(m_capture) == nullptr) {
    auto const scroll = std::dynamic_pointer_cast<ScrollView>(m_touch.scroll.lock());
    if (scroll) {
      auto const r = WindowRect(scroll.get());
      float edge = 0.0f;
      if (m_touch.last.y < r.y + 30)
        edge = -7.0f;
      else if (m_touch.last.y > r.y + r.h - 30)
        edge = 7.0f;
      if (edge != 0) {
        scroll->scrollTo(scroll->offset() + edge, false);
        pointerEvent(PointerEvent::Move,
                     {.x = m_touch.last.x * scale(), .y = m_touch.last.y * scale()}, 1, 0, true);
      }
    }
  }
}
}  // namespace cr
