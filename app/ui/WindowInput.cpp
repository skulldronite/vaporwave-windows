// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/Anim.h"
#include "core/App.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/SelectableText.h"
#include "ui/TextInput.h"
#include "ui/WindowInternal.h"
#include "util/File.h"
#include "util/Log.h"
#include "util/Text.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <limits>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

void window_detail::CollectFocusable(Widget* w, std::vector<Widget*>& out) {
  if ((w == nullptr) || !w->visible || !w->a11y.exposed || !w->a11y.enabled || w->occluded) return;
  if (w->focusable) out.push_back(w);
  for (const auto& k : w->children())
    CollectFocusable(k.get(), out);
}
// input
void Window::setFocus(Widget* w) {
  if (w == m_focus) return;
  auto* const focused = GetFocus();
  if ((w == nullptr || dynamic_cast<TextInput*>(w) == nullptr) && focused != m_hwnd &&
      focused != nullptr && m_edits.contains(focused))
    SetFocus(m_hwnd);

  Widget* old = m_focus;
  m_focus = w;
  if (old != nullptr) old->focusChanged(false);
  if (m_focus != nullptr) {
    m_focus->focusChanged(true);
    auto const target = m_focus->shared_from_this();
    // Pointer selection must not reveal an entire multiline text block. Other controls and
    // keyboard or screen-reader focus still reveal their target inside enclosing viewports.
    if (m_kbFocus || dynamic_cast<SelectableText*>(w) == nullptr) {
      for (Widget* ancestor = target->parent(); ancestor != nullptr;
           ancestor = ancestor->parent()) {
        if (auto* scroll = dynamic_cast<ScrollView*>(ancestor)) {
          Point const top = scroll->toWindow(Point{});
          Point const at = target->toWindow(Point{});
          float const bottom = at.y + target->bounds().h;
          float const viewBottom = top.y + scroll->bounds().h;
          if (at.y < top.y)
            scroll->scrollTo(scroll->offset() + at.y - top.y, false);
          else if (bottom > viewBottom)
            scroll->scrollTo(scroll->offset() + std::min(at.y - top.y, bottom - viewBottom), false);
        }
      }
    }
    UiaFocusChanged(m_focus);
  }
  requestFrame();
}
void Window::capture(Widget* w) {
  m_capture = w;
  if (w != nullptr)
    SetCapture(m_hwnd);
  else if (GetCapture() == m_hwnd)
    ReleaseCapture();
}
void Window::forget(Widget* w) {
  if (auto const target = m_touch.target.lock())
    for (auto const* owner = target.get(); owner != nullptr; owner = owner->parent())
      if (owner == w) {
        // Virtual lists retire the row under a moving finger. Keep the scroll gesture
        // attached to its viewport instead of ending it or turning its release into a tap.
        auto const scroll = m_touch.scroll.lock();
        if (m_touch.scrolling && scroll && scroll.get() != w)
          m_touch.target = scroll;
        else
          m_touch = {};
        break;
      }
  if (m_hover == w) m_hover = nullptr;
  std::erase(m_hoverChain, w);
  if (m_capture == w) m_capture = nullptr;
  if (m_focus == w) m_focus = nullptr;
  if (m_ncPressed == w) m_ncPressed = nullptr;
  for (auto const& p : m_popups)
    if (p->prevFocus == w) p->prevFocus = nullptr;
}

void Window::focusNext(bool back) {
  std::vector<Widget*> list;
  CollectFocusable(navRoot(), list);
  if (list.empty()) return;
  size_t i = 0;
  bool found = false;
  for (; i < list.size(); ++i)
    if (list[i] == m_focus) {
      found = true;
      break;
    }
  size_t n = back ? list.size() - 1 : 0;
  if (found) n = back ? (i + list.size() - 1) % list.size() : (i + 1) % list.size();
  setFocus(list[n]);
}

// the widget under the pointer and all its ancestors count as hovered; enter / leave fire only for
// the ones that change
void Window::setHover(Widget* w) {
  std::vector<Widget*> now;
  for (Widget* x = w; x != nullptr; x = x->parent())
    now.push_back(x);
  std::vector<Widget*> old = m_hoverChain;
  m_hover = w;
  m_hoverChain = now;
  for (Widget* x : old)
    if (std::ranges::find(now, x) == now.end()) x->hover(false);  // inner to outer
  for (size_t i = now.size(); i-- > 0;)
    if (std::ranges::find(old, now[i]) == old.end()) now[i]->hover(true);  // outer to inner
  // Leaving a child can reset the cursor while its clickable parent stays hovered.
  // Restore that surviving target's hover cursor after the child's leave notification.
  if (w != nullptr && std::ranges::find(old, w) != old.end()) w->hover(true);
}

void Window::pointerEvent(PointerEvent::Type t, Point px, int button, float wheel, bool touch) {
  if (!m_root) return;
  // Dismissing a popup consumes the whole click, including a delayed release.
  if (t == PointerEvent::Up && button == m_backdropRelease && button != 0) {
    m_backdropRelease = 0;
    return;
  }
  if (t == PointerEvent::Down) m_backdropRelease = 0;
  float const s = scale();
  Point const dip{.x = px.x / s, .y = px.y / s};
  m_lastPointer = dip;
  // popups sit above the page: input goes to the topmost one under the pointer; a click outside
  // closes a non-modal popup
  auto pick = [&](Point d) -> Widget* {
    for (size_t i = m_popups.size(); i-- > 0;) {
      Rect const b = m_popups[i]->w->bounds();
      if (b.contains(d)) return m_popups[i]->w->hitTest(Point{.x = d.x - b.x, .y = d.y - b.y});
      if (m_popups[i]->modal) return nullptr;
    }
    return nullptr;
  };
  auto const under = [&](Point d) -> Widget* {
    if (!m_popups.empty()) return pick(d);
    return m_root->hitTest(d);
  };
  if (!m_popups.empty() && (m_capture == nullptr) && (pick(dip) == nullptr)) {
    if (t == PointerEvent::Down &&
        (!m_popups.back()->modal || m_popups.back()->w->dismissOnBackdrop)) {
      m_backdropRelease = button;
      closePopups();
    }
    if (t == PointerEvent::Move || t == PointerEvent::Leave) {
      setHover(nullptr);
    }
    return;
  }
  if (t == PointerEvent::Down || t == PointerEvent::Wheel || t == PointerEvent::Leave) hideTip();
  Widget* target = (m_capture != nullptr) ? m_capture : under(dip);
  if (t == PointerEvent::Down && dynamic_cast<TextInput*>(m_focus) != nullptr) {
    auto const* input = dynamic_cast<TextInput*>(m_focus);
    auto const peer = input->focusPeer.lock();
    bool inside = false;
    for (Widget const* owner = target; owner != nullptr; owner = owner->parent())
      inside = inside || owner == input || owner == peer.get();
    if (!inside) setFocus(nullptr);
  }
  if (t == PointerEvent::Move || t == PointerEvent::Leave) {
    Widget* want = t == PointerEvent::Leave ? nullptr : under(dip);
    if (want != m_hover) hideTip();
    if (want != m_hover && (want != nullptr)) SetTimer(m_hwnd, kTimerTip, 550, nullptr);
    if (want == nullptr) KillTimer(m_hwnd, kTimerTip);
    if (want != m_hover) {
      setHover(want);
      if (m_hover == nullptr) m_cursor = IDC_ARROW;
    }
    if (t == PointerEvent::Leave) return;
  }
  PointerEvent e;
  e.type = t;
  e.button = button;
  e.wheel = wheel;
  e.touch = touch;
  e.shift = GetKeyState(VK_SHIFT) < 0;
  e.ctrl = GetKeyState(VK_CONTROL) < 0;
  for (Widget* w = target; w != nullptr; w = w->parent()) {
    e.pos = w->toLocal(dip);
    if (w->pointer(e)) break;
  }
  // WM_SETCURSOR precedes WM_MOUSEMOVE. Apply the newly chosen subregion cursor now,
  // including when the pointer stops on the first frame over an inline control.
  if (t == PointerEvent::Move && m_trackingClient) SetCursor(LoadCursorW(nullptr, m_cursor));
}

int Window::hitCode(POINT c) {
  RECT rc;
  GetClientRect(m_hwnd, &rc);
  UINT const dpi = static_cast<UINT>(m_dpi);
  if (IsZoomed(m_hwnd) == 0) {
    int const side =
        GetSystemMetricsForDpi(SM_CXFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
    int const top = std::max(4, side - 2);
    const bool L = c.x < side, R = c.x >= rc.right - side, T = c.y < top,
               B = c.y >= rc.bottom - side;
    if (T && L) return HTTOPLEFT;
    if (T && R) return HTTOPRIGHT;
    if (B && L) return HTBOTTOMLEFT;
    if (B && R) return HTBOTTOMRIGHT;
    if (L) return HTLEFT;
    if (R) return HTRIGHT;
    if (T) return HTTOP;
    if (B) return HTBOTTOM;
  }
  const Point dip = toDip(c);
  if (!m_popups.empty() && topWidgetAt(dip) != nullptr) return HTCLIENT;
  if (m_root)
    if (Widget* w = m_root->hitTest(dip)) return w->ncHit(w->toLocal(dip));
  return HTCLIENT;
}

}  // namespace cr
