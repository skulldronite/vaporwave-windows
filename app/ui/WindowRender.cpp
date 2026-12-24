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
#include "util/File.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <format>
#include <limits>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

// frame loop
int Window::run() {
  bool quit = false;
  while (!quit) {
    if (m_wakeAt > 0 && NowMs() >= m_wakeAt) {  // a paced animation is due its next frame
      m_wakeAt = 0;
      m_dirty = true;
    }
    bool const want = (m_dirty || m_layoutDirty || m_animating) && (IsIconic(m_hwnd) == 0);
    // Frames the GPU has not finished only pile up and show out of date: while it is behind, take
    // input and draw once it has caught up (the latest state, not every state on the way). A GPU
    // that never answers is not waited for beyond half a second.
    bool const gpuBehind = want && m_gfx.gpuBusy();
    if (!gpuBehind) m_gpuWaitSince = 0;
    if (gpuBehind && m_gpuWaitSince == 0) m_gpuWaitSince = NowMs();
    if (gpuBehind && NowMs() - m_gpuWaitSince < 500) {
      MsgWaitForMultipleObjects(0, nullptr, FALSE, 2, QS_ALLINPUT);
      pump(quit);
      continue;
    }
    if (want) {
      HANDLE h = m_gfx.frameWaitable();
      auto const waitStart = std::chrono::steady_clock::now();
      DWORD const r = MsgWaitForMultipleObjectsEx(1, &h, 1000, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
      auto const waitedMs =
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - waitStart)
              .count();
      if (waitedMs > 60)
        lag::Note("waited {:.0f} ms for a frame slot or a message (result {})", waitedMs, r);
      {
        lag::Span const span("handling queued messages", 60);
        pump(quit);
      }
      if (quit) break;
      if (r == WAIT_OBJECT_0 || r == WAIT_TIMEOUT) render();
    } else {
      // nothing to draw: sleep until something happens or a paced animation is due
      double const left = std::max(1.0, std::ceil(m_wakeAt - NowMs()));
      DWORD const wait = m_wakeAt > 0 ? static_cast<DWORD>(left) : INFINITE;
      MsgWaitForMultipleObjects(0, nullptr, FALSE, wait, QS_ALLINPUT);
      pump(quit);
    }
  }
  return m_exitCode;  // what PostQuitMessage was given
}

void Window::pump(bool& quit) {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE) != 0) {
    if (msg.message == WM_QUIT) {
      m_exitCode = static_cast<int>(msg.wParam);
      quit = true;
      return;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  m_dead.clear();
}

void Window::setRoot(std::shared_ptr<Widget> root) {
  m_root = std::move(root);
  m_hover = m_capture = nullptr;
  m_hoverChain.clear();
  setFocus(nullptr);
  requestLayout();
  UiaStructureChanged();
}

void Window::layout() {
  m_layoutDirty = false;
  const auto [w, h] = clientSize();
  if (!m_root) return;
  m_root->measure(Size{.w = w, .h = h});
  m_root->arrange(Rect{.x = 0, .y = 0, .w = w, .h = h});
  // Popups must keep their content and buttons inside the window after a resize or DPI change too.
  for (auto const& popup : m_popups) {
    Size const size = popup->w->desired(Size{.w = w, .h = h});
    Rect const old = popup->w->bounds();
    float const x = popup->modal ? (w - size.w) / 2 : old.x;
    float const y = popup->modal ? (h - size.h) / 2 - 20 : old.y;
    popup->w->arrange(Rect{.x = std::clamp(x, 8.0f, std::max(8.0f, w - size.w - 8)),
                           .y = std::clamp(y, 8.0f, std::max(8.0f, h - size.h - 8)),
                           .w = size.w,
                           .h = size.h});
  }
  for (auto& e : m_edits)
    e.second->place();
}

void Window::render() {
  window_trace::Step const trace("render");
  if (!m_root || (IsIconic(m_hwnd) != 0)) return;
  double const now = NowMs();
  lag::Note("frame at {:.3f} ms", now);
  Animator::I().setFrameTime(now);
  if (m_gfx.generation() != m_gfxGen) {
    m_gfxGen = m_gfx.generation();
    m_text.gfxChanged();
    m_images.gfxChanged();
    m_layoutDirty = true;
  }
  lag::Span const whole("render", 40);
  if (m_layoutDirty) {
    lag::Span const span("layout", 15);
    layout();
  }
  // Layout can be expensive. Keep the presented buffers alive until it has finished.
  RECT pixels{};
  GetClientRect(m_hwnd, &pixels);
  m_gfx.resize(pixels.right - pixels.left, pixels.bottom - pixels.top);
  if (m_gfx.width() != static_cast<UINT>(pixels.right) ||
      m_gfx.height() != static_cast<UINT>(pixels.bottom)) {
    m_dirty = true;
    return;
  }
  if (m_gfx.generation() != m_gfxGen) {
    m_gfxGen = m_gfx.generation();
    m_text.gfxChanged();
    m_images.gfxChanged();
  }
  Color const bg = Pal().bg;
  m_gfx.comp().setBackground(bg.r, bg.g, bg.b);
  if (!m_gfx.begin(m_dpi)) {
    m_dirty = true;
    return;
  }
  m_dirty = false;
  // Touch momentum follows display frames, rather than the 33 ms housekeeping timer.
  if (auto const scroll = std::dynamic_pointer_cast<ScrollView>(m_inertiaScroll.lock())) {
    float const dt = static_cast<float>(std::clamp(now - m_inertiaTime, 0.0, 50.0));
    float const previous = scroll->offset();
    scroll->scrollTo(previous + m_touchVelocity * dt, false);
    m_touchVelocity *= std::exp(-dt / 240.0f);
    m_inertiaTime = now;
    if (std::abs(m_touchVelocity) < .015f || (dt > 0 && previous == scroll->offset()))
      m_inertiaScroll.reset();
  }
  {
    Painter p(m_gfx.dc(), &m_text);
    p.clear(Pal().bg);
    if (vw::CurrentLanguage().rtl) p.mirrorAcross(clientSize().w);
    {
      lag::Span const span("paint", 25);
      m_root->paint(p);
    }
    const auto [winW, winH] = clientSize();
    m_themeFade.paint(p, Size{.w = winW, .h = winH});
    for (size_t i = m_closing.size(); i-- > 0;)
      if (!m_closing[i]->appear.moving()) {
        m_dead.push_back(m_closing[i]);
        m_closing.erase(m_closing.begin() + static_cast<std::ptrdiff_t>(i));
      }
    std::vector<std::shared_ptr<Popup>> shown;
    if (!m_closing.empty() || !m_popups.empty()) {  // nothing to build on most frames
      shown = m_closing;
      shown.insert(shown.end(), m_popups.begin(), m_popups.end());
    }
    std::ranges::sort(shown, {}, &Popup::order);
    bool hasModalBackdrop = false;
    Widget const* previousPopup = nullptr;
    for (auto const& pp : shown) {
      float const backdrop = pp->appear.value();
      float const a = backdrop * pp->presence.value();
      if (pp->modal && !(pp->w->shareModalBackdrop && hasModalBackdrop))
        p.fillRect(Rect{.x = 0, .y = 0, .w = winW, .h = winH},
                   WithAlpha(Pal().scrim, Pal().scrim.a * backdrop));
      hasModalBackdrop = hasModalBackdrop || pp->modal;
      if (pp->w->dimPreviousPopup && (previousPopup != nullptr))
        p.fillRound(previousPopup->bounds(), 22, WithAlpha(Pal().scrim, Pal().scrim.a * a));
      previousPopup = pp->w.get();
      Rect const b = pp->w->bounds();
      for (int layer = 3; layer >= 1;
           --layer) {  // soft shadow: three widening translucent rounded rectangles
        const auto k = static_cast<float>(layer);
        p.fillRound(
            Rect{.x = b.x - k * 3, .y = b.y - k * 2 + 4, .w = b.w + k * 6, .h = b.h + k * 6},
            22 + k * 3, Color{.r = 0, .g = 0, .b = 0, .a = 0.05f * a});
      }
      p.save();
      p.translate(b.x, b.y + (1 - a) * 8);
      p.pushOpacity(a, Rect{.x = 0, .y = 0, .w = b.w, .h = b.h}.inflated(24));
      pp->w->paint(p);
      p.popOpacity();
      p.restore();
    }
    drawControllerFocus(p);
    if (m_toast.value() > 0.01f && !m_toastText.empty()) {
      TextStyle ts;
      ts.size = 14;
      ts.trim = false;
      auto const l = m_text.layout(m_toastText, ts, 600);
      DWRITE_TEXT_METRICS tm{};
      l->GetMetrics(&tm);
      const float a = m_toast.value(), w = tm.widthIncludingTrailingWhitespace + 40, h = 44;
      Rect const b{.x = (winW - w) / 2, .y = winH - 90 + (1 - a) * 16, .w = w, .h = h};
      p.fillRound(Rect{.x = b.x - 2, .y = b.y + 3, .w = b.w + 4, .h = b.h + 4}, 24,
                  Color{.r = 0, .g = 0, .b = 0, .a = 0.18f * a});
      p.fillRound(b, 22, WithAlpha(Pal().highest, a));
      p.drawText(l.Get(), Point{.x = b.x + 20, .y = b.y + (h - tm.height) / 2},
                 WithAlpha(Pal().text, a));
    }
    if (m_tip) {
      float const a = m_tip->appear.value();
      Rect const b = m_tip->w->bounds();
      p.save();
      p.translate(b.x, b.y);
      p.pushOpacity(a, Rect{.x = 0, .y = 0, .w = b.w, .h = b.h}.inflated(24));
      m_tip->w->paint(p);
      p.popOpacity();
      p.restore();
    }
    if (m_opt.hud) {
      m_frameTimes.push_back(now);
      while (!m_frameTimes.empty() && now - m_frameTimes.front() > 1000)
        m_frameTimes.erase(m_frameTimes.begin());
      const auto buf = std::format(L"{} frames in the last second", m_frameTimes.size());
      TextStyle s;
      s.size = 12;
      s.trim = false;
      auto const l = m_text.layout(buf, s, 400);
      p.drawText(l.Get(), Point{.x = 12, .y = clientSize().h - 26}, Pal().textDim);
    }
  }
  {
    lag::Span const span("end + present", 25);
    if (!m_gfx.end()) m_dirty = true;
  }
  if (m_gfx.generation() != m_gfxGen) m_dirty = true;
  // Align transparent native input targets with the final scrolling frame.
  for (auto& edit : m_edits)
    edit.second->place(true);
  // An opaque native edit cannot participate in the popup's fade or slide. Reveal it only
  // after presenting the final composited frame, and hide it before the closing transition.
  bool revealEdits = false;
  for (auto const& popup : m_popups) {
    if (!popup->w->nativeContentVisible && popup->appear.value() >= 1.0f &&
        popup->presence.value() >= 1.0f) {
      popup->w->nativeContentVisible = true;
      revealEdits = true;
    }
  }
  if (revealEdits)
    for (auto& edit : m_edits)
      edit.second->place();
  // Layout and scrolling can move a different item under a stationary pointer.
  if (m_trackingClient && !m_touchPointer && m_capture == nullptr) {
    Widget* const under = topWidgetAt(m_lastPointer);
    if (under != m_hover) {
      hideTip();
      setHover(under);
    }
    if (under != nullptr) {
      PointerEvent event;
      event.type = PointerEvent::Move;
      for (Widget* w = under; w != nullptr; w = w->parent()) {
        event.pos = w->toLocal(m_lastPointer);
        if (auto* row = dynamic_cast<TrackRow*>(w)) {
          row->pointer(event);
          break;
        }
      }
    }
    SetCursor(LoadCursorW(nullptr, m_cursor));
  }
  m_animating = Animator::I().tick();
}

void Window::onSize() {
  hideTip();
  m_layoutDirty = true;
  m_dirty = true;
}

}  // namespace cr
