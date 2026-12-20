// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/Anim.h"
#include "core/App.h"
#include "gfx/LagLog.h"
#include "gfx/WindowTrace.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/WindowInternal.h"
#include "ui/WindowIcons.h"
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
#include <utility>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

Window*& window_detail::CreatingWindow() {
  thread_local Window* creating = nullptr;
  return creating;
}

LRESULT CALLBACK Window::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCCREATE) {
    Window* const self = std::exchange(CreatingWindow(), nullptr);
    // Without the link the window could not reach its object, so creation fails instead.
    if (self == nullptr || SetPropW(h, kWindowProp, self) == FALSE) return FALSE;
    self->m_hwnd = h;
    return self->handle(h, m, w, l);
  }
  auto* const self = static_cast<Window*>(GetPropW(h, kWindowProp));
  if (self == nullptr)
    return DefWindowProcW(h, m, w, l);  // messages that arrive before WM_NCCREATE
  // A window must remove its properties before it is gone; WM_NCDESTROY is the last message it
  // receives.
  if (m == WM_NCDESTROY) RemovePropW(h, kWindowProp);
  return self->handle(h, m, w, l);
}

namespace {
CaptionButton* CaptionButtonAt(Widget* root, Point dip) {
  Widget* w = (root != nullptr) ? root->hitTest(dip) : nullptr;
  return dynamic_cast<CaptionButton*>(w);
}

}  // namespace

LRESULT Window::handle(HWND h, UINT m, WPARAM w, LPARAM l) {
  window_trace::Message const trace(h, m, w);
  if (lag::Enabled() &&
      (m == WM_MOUSEWHEEL || m == WM_KEYDOWN || m == WM_LBUTTONDOWN || m == WM_SIZE)) {
    // how long this input sat in the queue before the window got it
    auto const waited = static_cast<long>(GetTickCount() - static_cast<DWORD>(GetMessageTime()));
    if (waited > 100) lag::Note("message 0x{:04X} waited {} ms in the queue", m, waited);
  }
  if (onMessage) {
    LRESULT r = 0;
    if (onMessage(m, w, l, r)) return r;
  }
  // Touch handled through WM_POINTER must not activate again through promoted mouse input.
  if (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST &&
      (static_cast<ULONG_PTR>(GetMessageExtraInfo()) & 0xFFFFFF80u) == 0xFF515780u)
    return 0;
  switch (m) {
    case WM_POINTERDOWN:
    case WM_POINTERUPDATE:
    case WM_POINTERUP: {
      UINT32 const id = GET_POINTERID_WPARAM(w);
      POINTER_INFO info{};
      if (!GetPointerInfo(id, &info) || info.pointerType != PT_TOUCH) break;
      if (m != WM_POINTERDOWN && (!m_touch.active || m_touch.id != id)) return 0;
      if (m == WM_POINTERDOWN && m_touch.active) return 0;
      POINT pt = info.ptPixelLocation;
      ScreenToClient(h, &pt);
      touchEvent(m == WM_POINTERDOWN ? PointerEvent::Down :
                 m == WM_POINTERUP ? PointerEvent::Up : PointerEvent::Move,
                 {static_cast<float>(pt.x), static_cast<float>(pt.y)},
                 (info.pointerFlags & POINTER_FLAG_CANCELED) != 0);
      if (m == WM_POINTERDOWN && m_touch.active) m_touch.id = id;
      return 0;
    }
    case WM_POINTERCAPTURECHANGED:
      if (m_touch.active && m_touch.id == GET_POINTERID_WPARAM(w)) cancelTouch();
      return 0;
    case WM_CANCELMODE:
      cancelTouch();
      break;
    case WM_ACTIVATEAPP:
      if (!w) { cancelTouch(); m_padReady = false; m_padRepeat.reset(); }
      break;
    case WM_NCCALCSIZE:
      if (w != 0u) {  // our title bar: the client area is the whole window
        auto* p = reinterpret_cast<NCCALCSIZE_PARAMS*>(l);
        if (IsZoomed(h) != 0) {  // a maximised window extends past the screen edge by its frame
          UINT const dpi = GetDpiForWindow(h);
          int const fx = GetSystemMetricsForDpi(SM_CXFRAME, dpi) +
                         GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
          int const fy = GetSystemMetricsForDpi(SM_CYFRAME, dpi) +
                         GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
          p->rgrc[0].left += fx;
          p->rgrc[0].right -= fx;
          p->rgrc[0].top += fy;
          p->rgrc[0].bottom -= fy;
        }
        return 0;
      }
      break;
    case WM_NCHITTEST: {
      POINT pt{.x = GET_X_LPARAM(l), .y = GET_Y_LPARAM(l)};
      ScreenToClient(h, &pt);
      return hitCode(pt);
    }
    case WM_GETOBJECT: {
      LRESULT const r = UiaHandleGetObject(h, w, l);
      if (r != 0) return r;
      break;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      BeginPaint(h, &ps);
      EndPaint(h, &ps);
      m_dirty = true;
      return 0;
    }
    case WM_GETMINMAXINFO: {
      auto* mm = reinterpret_cast<MINMAXINFO*>(l);
      UINT const dpi = GetDpiForWindow(h);
      mm->ptMinTrackSize.x = MulDiv(800, static_cast<int>(dpi), 96);
      mm->ptMinTrackSize.y = MulDiv(600, static_cast<int>(dpi), 96);
      return 0;
    }
    case WM_SIZE:
      if (w != SIZE_MINIMIZED && (m_gfx.dc() != nullptr)) {
        lag::Span const span("WM_SIZE (resize + draw)", 40);
        // Keep the last presented surface intact while waiting for earlier GPU work.
        m_gfx.waitForGpu(100);
        onSize();
        render();  // draw during a live resize too (the modal size loop does not reach our loop)
      }
      return 0;
    case WM_DPICHANGED: {
      m_dpi = static_cast<float>(HIWORD(w));
      ApplyWindowIcons(h, Pal().dark);
      auto const* r = reinterpret_cast<const RECT*>(l);
      SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
      m_text.clear();
      requestLayout();
      return 0;
    }
    case WM_DISPLAYCHANGE:
      requestFrame();
      break;
    case WM_SETCURSOR:
      if (LOWORD(l) == HTCLIENT) {
        SetCursor(LoadCursorW(nullptr, m_cursor));
        return TRUE;
      }
      break;
    case WM_MOUSEMOVE:
      if (!m_trackingClient) {
        TRACKMOUSEEVENT t{
            .cbSize = sizeof(t), .dwFlags = TME_LEAVE, .hwndTrack = h, .dwHoverTime = 0};
        TrackMouseEvent(&t);
        m_trackingClient = true;
      }
      pointerEvent(
          PointerEvent::Move,
          Point{.x = static_cast<float>(GET_X_LPARAM(l)), .y = static_cast<float>(GET_Y_LPARAM(l))},
          0);
      return 0;
    case WM_MOUSELEAVE:
      m_trackingClient = false;
      if (!m_opt.noLeave) pointerEvent(PointerEvent::Leave, Point{}, 0);
      return 0;
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONDOWN:
      m_controllerFocus = false;
      m_kbFocus = false;
      pointerEvent(
          PointerEvent::Down,
          Point{.x = static_cast<float>(GET_X_LPARAM(l)), .y = static_cast<float>(GET_Y_LPARAM(l))},
          1);
      return 0;
    case WM_LBUTTONUP:
      pointerEvent(
          PointerEvent::Up,
          Point{.x = static_cast<float>(GET_X_LPARAM(l)), .y = static_cast<float>(GET_Y_LPARAM(l))},
          1);
      return 0;
    case WM_RBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
      pointerEvent(
          PointerEvent::Down,
          Point{.x = static_cast<float>(GET_X_LPARAM(l)), .y = static_cast<float>(GET_Y_LPARAM(l))},
          2);
      return 0;
    case WM_RBUTTONUP:
      pointerEvent(
          PointerEvent::Up,
          Point{.x = static_cast<float>(GET_X_LPARAM(l)), .y = static_cast<float>(GET_Y_LPARAM(l))},
          2);
      return 0;
    case WM_MOUSEWHEEL: {
      POINT pt{.x = GET_X_LPARAM(l), .y = GET_Y_LPARAM(l)};
      ScreenToClient(h, &pt);
      pointerEvent(PointerEvent::Wheel,
                   Point{.x = static_cast<float>(pt.x), .y = static_cast<float>(pt.y)}, 0,
                   GET_WHEEL_DELTA_WPARAM(w) / static_cast<float>(WHEEL_DELTA));
      return 0;
    }
    case WM_CAPTURECHANGED:
      if (m_capture) {
        Widget* const previous = m_capture;
        m_capture = nullptr;
        PointerEvent cancelled;
        cancelled.type = PointerEvent::Leave;
        previous->pointer(cancelled);
      }
      m_capture = nullptr;
      break;
    // the caption buttons are non-client (so Windows 11 can show snap layouts on the maximise
    // button); their hover and clicks come here
    case WM_NCMOUSEMOVE: {
      if (!m_trackingNc) {
        TRACKMOUSEEVENT t{.cbSize = sizeof(t),
                          .dwFlags = TME_LEAVE | TME_NONCLIENT,
                          .hwndTrack = h,
                          .dwHoverTime = 0};
        TrackMouseEvent(&t);
        m_trackingNc = true;
      }
      POINT pt{.x = GET_X_LPARAM(l), .y = GET_Y_LPARAM(l)};
      ScreenToClient(h, &pt);
      pointerEvent(PointerEvent::Move,
                   Point{.x = static_cast<float>(pt.x), .y = static_cast<float>(pt.y)}, 0);
      break;
    }
    case WM_NCMOUSELEAVE:
      m_trackingNc = false;
      pointerEvent(PointerEvent::Leave, Point{}, 0);
      break;
    case WM_NCLBUTTONDOWN:
      if (w == HTMINBUTTON || w == HTMAXBUTTON || w == HTCLOSE) {
        POINT pt{.x = GET_X_LPARAM(l), .y = GET_Y_LPARAM(l)};
        ScreenToClient(h, &pt);
        if (CaptionButton* b = CaptionButtonAt(m_root.get(), toDip(pt))) {
          b->press(true);
          m_ncPressed = b;
        }
        return 0;
      }
      break;
    case WM_NCLBUTTONUP:
      if (w == HTMINBUTTON || w == HTMAXBUTTON || w == HTCLOSE) {
        POINT pt{.x = GET_X_LPARAM(l), .y = GET_Y_LPARAM(l)};
        ScreenToClient(h, &pt);
        CaptionButton* b = CaptionButtonAt(m_root.get(), toDip(pt));
        if (m_ncPressed != nullptr) m_ncPressed->press(false);
        if ((b != nullptr) && b == m_ncPressed) b->activate();
        m_ncPressed = nullptr;
        return 0;
      }
      break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
      m_controllerFocus = false;
      KeyEvent e;
      e.vk = static_cast<UINT>(w);
      e.shift = GetKeyState(VK_SHIFT) < 0;
      e.ctrl = GetKeyState(VK_CONTROL) < 0;
      e.alt = GetKeyState(VK_MENU) < 0;
      e.repeat = (l & (LPARAM{1} << 30)) != 0;
      hideTip();
      for (Widget* owner = m_focus; owner != nullptr; owner = owner->parent())
        if (owner->captureKey(e)) return 0;
      if (e.vk == VK_ESCAPE && !m_popups.empty()) {
        if ((m_focus != nullptr) && m_focus->key(e)) return 0;
        closePopups();
        return 0;
      }
      if (e.vk == VK_TAB) {
        m_kbFocus = true;
        focusNext(e.shift);
        return 0;
      }
      if (e.vk == VK_SPACE || e.vk == VK_RETURN) m_kbFocus = true;
      bool const arrow = e.vk == VK_LEFT || e.vk == VK_RIGHT ||
                         e.vk == VK_UP || e.vk == VK_DOWN;
      if (m_popups.empty() && !arrow && e.vk != VK_TAB && e.vk != VK_RETURN &&
          dynamic_cast<TextInput*>(m_focus) == nullptr && onKey && onKey(e))
        return 0;
      if ((m_focus != nullptr) && m_focus->key(e)) return 0;
      if (m_focus != nullptr && dynamic_cast<TextInput*>(m_focus) == nullptr &&
          (e.vk == VK_UP || e.vk == VK_DOWN)) {
        for (Widget* ancestor = m_focus->parent(); ancestor != nullptr;
             ancestor = ancestor->parent())
          if (auto* scroll = dynamic_cast<ScrollView*>(ancestor); scroll && scroll->key(e))
            return 0;
      }
      if (m_popups.empty() && onKey && onKey(e)) return 0;
      break;
    }
    case WM_CHAR:
      if ((m_focus != nullptr) && m_focus->character(static_cast<wchar_t>(w))) return 0;
      break;
    case WM_SETFOCUS:
      requestFrame();
      break;
    case WM_SETTINGCHANGE:
      // Re-theme when high contrast was switched, or when the system's light / dark choice differs
      // from the one the palette was built for. Comparing the actual state does not depend on which
      // name the broadcast carries.
      if (w == SPI_SETHIGHCONTRAST || SystemPrefersDark() != m_systemDark) applyTheme();
      break;
    case WM_THEMECHANGED:
    case WM_SYSCOLORCHANGE:
      applyTheme();
      requestLayout();
      break;
    case WM_TIMER:
      onTimer(w);
      return 0;
    case WM_APP + 1:
      m_images.pump();
      requestFrame();
      return 0;
    case WM_WINDOWPOSCHANGED:
      for (auto& e : m_edits)
        e.second->place();
      break;  // the native text boxes float above the window
    case WM_CLOSE:
      DestroyWindow(h);
      return 0;
    case WM_DESTROY:
      if (m_dropTarget != nullptr) {  // drag and drop must be revoked while the window still exists
        RevokeDragDrop(h);
        m_dropTarget.Reset();
      }
      UiaShutdown();
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(h, m, w, l);
}

}  // namespace cr
