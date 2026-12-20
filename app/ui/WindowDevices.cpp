// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/WindowInternal.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/ControllerKeyboard.h"
#include "ui/TouchKeyboard.h"
#include <xinput.h>
#include <cmath>
#include <limits>

namespace cr {
namespace {
Rect WindowRect(Widget* w) {
  Point const p = w->toWindow({});
  return {.x = p.x, .y = p.y, .w = w->bounds().w, .h = w->bounds().h};
}
bool Within(Widget* w, Widget* root) {
  for (; w; w = w->parent()) if (w == root) return true;
  return false;
}
bool VisibleTarget(Widget* w, bool clip = true) {
  if (w->bounds().w <= 0 || w->bounds().h <= 0) return false;
  Rect const r = WindowRect(w);
  Point const center{r.x + r.w / 2, r.y + r.h / 2};
  for (auto* p = w; p; p = p->parent()) {
    if (!p->visible || !p->a11y.exposed || !p->a11y.enabled || p->occluded) return false;
    if (clip && dynamic_cast<ScrollView*>(p) && !WindowRect(p).contains(center)) return false;
  }
  return true;
}
ScrollView* NearestScroll(Widget* target) {
  for (auto* w = target; w; w = w->parent())
    if (auto* s = dynamic_cast<ScrollView*>(w); s && s->canScroll()) return s;
  return nullptr;
}
ScrollView* FirstScroll(Widget* w) {
  if (!w || !w->visible || !w->a11y.exposed || w->occluded) return nullptr;
  if (auto* s = dynamic_cast<ScrollView*>(w); s && s->canScroll()) return s;
  for (auto const& child : w->children()) if (auto* s = FirstScroll(child.get())) return s;
  return nullptr;
}
}

Widget* Window::touchTarget(Point dip) {
  auto* exact = topWidgetAt(dip);
  if (!exact) return nullptr;
  // Prefer exact actionable hits. Expand only otherwise, bounded by clipping and 8 DIPs.
  for (auto* w = exact; w; w = w->parent()) if (w->focusable || w->directTouch()) return exact;
  std::vector<Widget*> choices;
  window_detail::CollectFocusable(m_popups.empty() ? m_root.get() : m_popups.back()->w.get(), choices);
  Widget* closest = exact;
  float distance = 65;
  for (auto* w : choices) {
    if (!VisibleTarget(w)) continue;
    Rect const r = WindowRect(w);
    float const x = std::max({r.x - dip.x, 0.0f, dip.x - r.x - r.w});
    float const y = std::max({r.y - dip.y, 0.0f, dip.y - r.y - r.h});
    float const d = x*x + y*y;
    if (d < distance) { distance = d; closest = w; }
  }
  return closest;
}

void Window::cancelTouch() {
  if (m_touch.direct && m_capture) {
    auto const captured = m_capture->shared_from_this();
    captured->pointer(PointerEvent{.type = PointerEvent::Leave, .touch = true});
    // An outside release clears all existing drag/press state without invoking a button.
    pointerEvent(PointerEvent::Up, {-100000, -100000}, 1, 0, true);
    capture(nullptr);
  }
  m_touch = {};
  m_inertiaScroll.reset();
  m_touchVelocity = 0;
}

void Window::touchEvent(PointerEvent::Type type, Point pixels, bool cancelled) {
  if (cancelled) { cancelTouch(); return; }
  Point dip{pixels.x / scale(), pixels.y / scale()};
  double const now = NowMs();
  if (type == PointerEvent::Down) {
    cancelTouch();
    m_kbFocus = m_controllerFocus = false;
    hideTip(); setHover(nullptr);
    Widget* target = touchTarget(dip);
    if (!target) { pointerEvent(type, pixels, 1, 0, true); return; }
    m_touch.active = true;
    m_touch.start = m_touch.last = dip;
    m_touch.started = m_touch.lastTime = now;
    m_touch.target = target->shared_from_this();
    if (auto* scroll = NearestScroll(target)) {
      scroll->stopMotion(); m_touch.scroll = scroll->shared_from_this();
    }
    for (auto* owner = target; owner; owner = owner->parent()) {
      if (dynamic_cast<ScrollView*>(owner)) break;
      if (owner->directTouch()) { m_touch.direct = true; break; }
      if (owner->focusable) break;
    }
    Rect const r = WindowRect(target);
    m_touch.routed = {std::clamp(dip.x, r.x + .1f, r.x + r.w - .1f),
                       std::clamp(dip.y, r.y + .1f, r.y + r.h - .1f)};
    if (m_touch.direct)
      pointerEvent(type, {m_touch.routed.x * scale(), m_touch.routed.y * scale()}, 1, 0, true);
    return;
  }
  if (!m_touch.active) return;
  if (m_touch.target.expired()) { cancelTouch(); return; }
  auto scroll = std::dynamic_pointer_cast<ScrollView>(m_touch.scroll.lock());
  if (type == PointerEvent::Move) {
    float const delta = dip.y - m_touch.last.y;
    float const distance = std::hypot(dip.x - m_touch.start.x, dip.y - m_touch.start.y);
    if (m_touch.direct) pointerEvent(type, pixels, 1, 0, true);
    else if (!m_touch.longPress && (m_touch.scrolling || distance > 9)) {
      m_touch.scrolling = true; // a swipe can never turn back into a tap, even at a boundary
      if (scroll) {
        scroll->scrollTo(scroll->offset() - delta, false);
        float const velocity = -delta / static_cast<float>(std::max(1.0, now - m_touch.lastTime));
        m_touch.velocity = std::clamp(m_touch.velocity * .35f + velocity * .65f, -3.0f, 3.0f);
      }
    }
    m_touch.last = dip; m_touch.lastTime = now;
    return;
  }
  if (type == PointerEvent::Up) {
    auto const saved = m_touch;
    m_touch = {};
    if (saved.direct) pointerEvent(type, pixels, 1, 0, true);
    else if (saved.scrolling && scroll && now - saved.lastTime < 100) {
      m_inertiaScroll = scroll; m_touchVelocity = saved.velocity; m_inertiaTime = now;
      requestFrame();
    } else if (!saved.scrolling && !saved.longPress &&
               std::hypot(dip.x - saved.start.x, dip.y - saved.start.y) < 10) {
      auto const target = saved.target.lock();
      if (target && VisibleTarget(target.get())) {
        Point const at{saved.routed.x * scale(), saved.routed.y * scale()};
        pointerEvent(PointerEvent::Down, at, 1, 0, true);
        pointerEvent(PointerEvent::Up, at, 1, 0, true);
        for (auto* owner = target.get(); owner; owner = owner->parent())
          if (dynamic_cast<TextInput*>(owner)) { RequestTouchKeyboard(m_hwnd); break; }
      }
    }
    setHover(nullptr);
  }
}

void Window::tickTouch(double now) {
  if (m_touch.active && !m_touch.direct && !m_touch.scrolling && !m_touch.longPress &&
      now - m_touch.started >= 550) {
    m_touch.longPress = true;
    if (auto target = m_touch.target.lock()) {
      KeyEvent context{.vk = VK_APPS};
      bool used = false;
      for (auto* w = target.get(); w && !used; w = w->parent()) used = w->key(context);
      if (!used) {
        Point const at{m_touch.start.x * scale(), m_touch.start.y * scale()};
        pointerEvent(PointerEvent::Down, at, 2, 0, true);
        pointerEvent(PointerEvent::Up, at, 2, 0, true);
      }
    }
  }
  // Queue grip drags auto-scroll near viewport edges. Sliders never auto-scroll.
  if (m_touch.active && m_touch.direct && m_capture &&
      dynamic_cast<Slider*>(m_capture) == nullptr) {
    auto scroll = std::dynamic_pointer_cast<ScrollView>(m_touch.scroll.lock());
    if (scroll) {
      auto r = WindowRect(scroll.get());
      float const edge = m_touch.last.y < r.y + 30 ? -7.0f :
                         m_touch.last.y > r.y + r.h - 30 ? 7.0f : 0.0f;
      if (edge != 0) {
        scroll->scrollTo(scroll->offset() + edge, false);
        pointerEvent(PointerEvent::Move,
          {m_touch.last.x * scale(), m_touch.last.y * scale()}, 1, 0, true);
      }
    }
  }
}

bool Window::inputKey(KeyEvent e) {
  auto focus = m_focus ? m_focus->shared_from_this() : nullptr;
  for (auto* owner = focus.get(); owner; owner = owner->parent())
    if (owner->captureKey(e)) return true;
  for (auto* owner = focus.get(); owner; owner = owner->parent())
    if (owner->key(e)) return true;
  if (e.vk == VK_ESCAPE && !m_popups.empty()) { closePopups(); return true; }
  return m_popups.empty() && onKey && onKey(e);
}

void Window::focusDirection(int dx, int dy) {
  Widget* root = m_popups.empty() ? m_root.get() : m_popups.back()->w.get();
  if (!root) return;
  std::vector<Widget*> all;
  window_detail::CollectFocusable(root, all);
  std::vector<Widget*> candidates;
  std::vector<Rect> rects;
  for (auto* w : all) if (VisibleTarget(w, false) && w != m_focus) {
    candidates.push_back(w); rects.push_back(WindowRect(w));
  }
  if (!m_focus || !Within(m_focus, root) || !VisibleTarget(m_focus)) {
    if (!candidates.empty()) setFocus(candidates.front());
    return;
  }
  int const next = DirectionalTarget(rects, WindowRect(m_focus), dx, dy);
  if (next >= 0) {
    // Stay inside a scrolling list while more items exist beyond its viewport.
    auto* scroll = NearestScroll(m_focus);
    if (dy && scroll && !Within(candidates[static_cast<size_t>(next)], scroll)) {
      float const before = scroll->offset();
      scroll->scrollTo(before + static_cast<float>(dy) * 80, false);
      if (scroll->offset() != before) { focusDirection(dx, dy); return; }
    }
    setFocus(candidates[static_cast<size_t>(next)]);
  } else if (auto* scroll = NearestScroll(m_focus); scroll && dy) {
    scroll->scrollTo(scroll->offset() + static_cast<float>(dy) * 80, false);
  }
}

void Window::padAction(PadAction action) {
  m_kbFocus = m_controllerFocus = true;
  hideTip(); setHover(nullptr);
  if (m_focus) m_focus->focusChanged(true);
  if (action == PadAction::Left || action == PadAction::Right ||
      action == PadAction::Up || action == PadAction::Down) {
    UINT const vk = action == PadAction::Left ? VK_LEFT : action == PadAction::Right ? VK_RIGHT :
                    action == PadAction::Up ? VK_UP : VK_DOWN;
    auto* slider = dynamic_cast<Slider*>(m_focus);
    bool const alongSlider = slider && (slider->vertical ? (vk == VK_UP || vk == VK_DOWN)
                                                       : (vk == VK_LEFT || vk == VK_RIGHT));
    bool const editor = alongSlider || (m_focus && !slider && m_focus->directTouch()) ||
                        dynamic_cast<TextInput*>(m_focus);
    bool const menu = !m_popups.empty() && m_popups.back()->w->a11y.role == Role::Menu;
    // Move-mode grips consume Up/Down; ordinary buttons let spatial focus navigate.
    if (m_focus && (editor || menu || m_focus->a11y.name == L"Reorder queue item") &&
        m_focus->key(KeyEvent{.vk = vk})) return;
    focusDirection(vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : 0,
                   vk == VK_UP ? -1 : vk == VK_DOWN ? 1 : 0);
  } else if (action == PadAction::Accept) {
    if (!m_focus) focusDirection(0, 1);
    else if (auto* input = dynamic_cast<TextInput*>(m_focus); input && input->controllerKeyboard)
      ShowControllerKeyboard(std::static_pointer_cast<TextInput>(input->shared_from_this()),
                             m_popups.empty() ? nullptr : m_popups.back()->w);
    else if (!inputKey(KeyEvent{.vk = VK_RETURN}) && m_focus && m_focus->invokable()) m_focus->invoke();
  } else if (action == PadAction::Back) {
    if (!inputKey(KeyEvent{.vk = VK_ESCAPE}) && onPadCommand) onPadCommand(action);
  } else if (action == PadAction::Context) {
    if (!inputKey(KeyEvent{.vk = VK_APPS}) && m_focus) {
      Rect const rect = WindowRect(m_focus);
      Point const at{(rect.x + rect.w / 2) * scale(), (rect.y + rect.h / 2) * scale()};
      pointerEvent(PointerEvent::Down, at, 2);
      pointerEvent(PointerEvent::Up, at, 2);
    }
  } else if (m_popups.empty() && onPadCommand) onPadCommand(action);
  else if (action == PadAction::PlayPause && !m_popups.empty())
    m_popups.back()->w->captureKey(KeyEvent{.vk = VK_SPACE});
  requestFrame();
}

void Window::pollController() {
  HWND const foreground = GetForegroundWindow();
  bool const active = !m_opt.hidden && foreground &&
                     GetAncestor(foreground, GA_ROOT) == m_hwnd && !IsIconic(m_hwnd);
  if (!active) { m_padReady = false; m_padRepeat.reset(); return; }
  using GetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
  static GetState get = [] {
    auto module = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return module ? reinterpret_cast<GetState>(GetProcAddress(module, "XInputGetState")) : nullptr;
  }();
  if (!get) return;
  double const now = NowMs();
  XINPUT_STATE state{};
  if (m_padIndex < 0) {
    if (now < m_padScanAt) return;
    m_padScanAt = now + 1000;
    for (DWORD index = 0; index < XUSER_MAX_COUNT; ++index)
      if (get(index, &state) == ERROR_SUCCESS) { m_padIndex = static_cast<int>(index); break; }
    if (m_padIndex < 0) return;
    m_padReady = false;
  } else if (get(static_cast<DWORD>(m_padIndex), &state) != ERROR_SUCCESS) {
    m_padIndex = -1; m_padReady = false; m_padRepeat.reset(); return;
  }
  unsigned buttons = state.Gamepad.wButtons;
  int const x = StickDirection(state.Gamepad.sThumbLX);
  int const y = StickDirection(state.Gamepad.sThumbLY);
  if (x < 0) buttons |= XINPUT_GAMEPAD_DPAD_LEFT;
  if (x > 0) buttons |= XINPUT_GAMEPAD_DPAD_RIGHT;
  if (y < 0) buttons |= XINPUT_GAMEPAD_DPAD_DOWN;
  if (y > 0) buttons |= XINPUT_GAMEPAD_DPAD_UP;
  if (!m_padReady) { m_padRepeat.reset(buttons); m_padReady = true; return; }
  unsigned const fired = m_padRepeat.update(buttons, 15, now);
  struct Binding { unsigned button; PadAction action; };
  static constexpr Binding bindings[] = {
    {XINPUT_GAMEPAD_DPAD_LEFT, PadAction::Left}, {XINPUT_GAMEPAD_DPAD_RIGHT, PadAction::Right},
    {XINPUT_GAMEPAD_DPAD_UP, PadAction::Up}, {XINPUT_GAMEPAD_DPAD_DOWN, PadAction::Down},
    {XINPUT_GAMEPAD_A, PadAction::Accept}, {XINPUT_GAMEPAD_B, PadAction::Back},
    {XINPUT_GAMEPAD_X, PadAction::PlayPause}, {XINPUT_GAMEPAD_Y, PadAction::Context},
    {XINPUT_GAMEPAD_LEFT_SHOULDER, PadAction::Previous},
    {XINPUT_GAMEPAD_RIGHT_SHOULDER, PadAction::Next}, {XINPUT_GAMEPAD_START, PadAction::Player}};
  for (auto const& binding : bindings) if (fired & binding.button) { padAction(binding.action); break; }
  int const scrollY = StickDirection(state.Gamepad.sThumbRY, 12000);
  if (scrollY) {
    Widget* root = m_popups.empty() ? m_root.get() : m_popups.back()->w.get();
    auto* scroll = NearestScroll(m_focus);
    if (!scroll || !Within(scroll, root)) scroll = FirstScroll(root);
    if (scroll) scroll->scrollTo(scroll->offset() - static_cast<float>(scrollY) * 18, true);
  }
}

void Window::drawControllerFocus(Painter& painter) {
  if (!m_controllerFocus || !m_focus || !VisibleTarget(m_focus)) return;
  if (!m_popups.empty() && !Within(m_focus, m_popups.back()->w.get())) return;
  painter.strokeRound(WindowRect(m_focus).inflated(2), 8, 1.5f, Pal().primary);
}
} // namespace cr
