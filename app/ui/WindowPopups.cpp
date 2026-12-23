// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/Anim.h"
#include "core/App.h"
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
#include <cmath>
#include <cstdio>
#include <format>
#include <iterator>
#include <limits>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

void Window::showPopup(std::shared_ptr<Widget> w, Point at, bool modal) {
  hideTip();
  const auto [winW, winH] = clientSize();
  Size const d = w->desired(Size{.w = winW, .h = winH});
  float x = at.x, y = at.y;
  if (at.x < 0) {
    x = (winW - d.w) / 2;
    y = (winH - d.h) / 2 - 20;
  } else if (y + d.h > winH - 8)
    y = std::max(8.0f, at.y - d.h);  // does not fit below: open upward
  x = std::clamp(x, 8.0f, std::max(8.0f, winW - d.w - 8));
  y = std::clamp(y, 8.0f, std::max(8.0f, winH - d.h - 8));
  w->nativeContentVisible = false;
  w->arrange(Rect{.x = x, .y = y, .w = d.w, .h = d.h});
  for (auto& e : m_edits)
    e.second->place();
  auto const p = std::make_shared<Popup>();
  p->w = w;
  p->modal = modal;
  p->order = ++m_popupOrder;
  p->prevFocus = m_focus;
  p->appear.animateTo(1, 140);
  if (!m_popups.empty() && m_popups.back()->w->suspendWhenCovered)
    m_popups.back()->presence.animateTo(0, 140);
  m_popups.push_back(p);
  // a modal dialog takes the keyboard: its first button is focused
  if (modal) {
    std::vector<Widget*> f;
    CollectFocusable(w.get(), f);
    if (!f.empty()) {
      auto const safe = std::ranges::find_if(f, [](Widget* control) {
        return control->a11y.name == Tr(L"Cancel") || control->a11y.name == Tr(L"Keep Editing") ||
               control->a11y.name == Tr(L"Go Back") ||
               control->a11y.name == Tr(L"Return to Editor");
      });
      setFocus(safe == f.end() ? f.back() : *safe);
    }
  }
  requestFrame();
}

void Window::closePopups() {
  if (m_popups.empty()) return;
  Widget* restore = m_popups.front()->prevFocus;
  for (auto const& p : m_popups) {
    p->w->popupClosed();
    p->w->nativeContentVisible = false;
    p->appear.animateTo(0, 120);
    m_closing.push_back(p);
  }  // fades out; a popup's own button may be running this call, so it is destroyed later
  m_popups.clear();
  for (auto& edit : m_edits)
    edit.second->place();
  requestFrame();
  m_hover = nullptr;
  m_hoverChain.clear();
  setFocus(restore);
  requestFrame();
}

void Window::closePopupsAfter(Widget* popup) {
  auto const it =
      std::ranges::find_if(m_popups, [popup](auto const& p) { return p->w.get() == popup; });
  if (it == m_popups.end() || std::next(it) == m_popups.end()) return;
  auto const first = std::next(it);
  Widget* restore = (*first)->prevFocus;
  for (auto closing = first; closing != m_popups.end(); ++closing) {
    (*closing)->w->popupClosed();
    (*closing)->w->nativeContentVisible = false;
    (*closing)->appear.animateTo(0, 120);
    m_closing.push_back(*closing);
  }
  m_popups.erase(first, m_popups.end());
  (*it)->presence.animateTo(1, 160);
  for (auto& edit : m_edits)
    edit.second->place();
  setHover(nullptr);
  setFocus(restore);
  requestFrame();
}

void Window::showToast(const std::wstring& toastText) {
  m_toastText = toastText;
  m_toastUntil = NowMs() + 2400;
  m_toast.animateTo(1, 180);
  SetTimer(m_hwnd, kTimerToast, 2400, nullptr);
  requestFrame();
}

Widget* Window::tipSource(Widget* w) {
  for (; w != nullptr; w = w->parent())
    if (!w->tooltip.empty()) return w;
  return nullptr;
}
void Window::hideTip() {
  KillTimer(m_hwnd, kTimerTip);
  if (m_tip) {
    m_tip.reset();
    requestFrame();
  }
}
void Window::showTip() {
  Widget const* src = tipSource(m_hover);
  if (src == nullptr) return;
  if (!m_popups.empty()) {
    const auto* ancestor = src;
    while ((ancestor != nullptr) && ancestor != m_popups.back()->w.get())
      ancestor = ancestor->parent();
    if (ancestor == nullptr) return;  // tooltips belong only to the foreground modal
  }
  struct TipWidget : Widget {
    std::wstring text;
    Size measure(Size) override {
      TextStyle s;
      s.size = 12.5f;
      s.trim = false;
      auto const m = H()->text().measure(text, s);
      return Size{.w = std::ceil(m.widthIncludingTrailingWhitespace) + 24,
                  .h = std::ceil(m.height) + 14};
    }
    void paint(Painter& p) override {
      Rect const r = localBounds();
      p.fillRound(r, 8, Pal().highest);
      p.strokeRound(r, 8, 1, WithAlpha(Pal().outlineVar, 0.8f));
      TextStyle s;
      s.size = 12.5f;
      s.trim = false;
      auto const l = p.text().layout(text, s, r.w);
      p.drawText(l.Get(), Point{.x = 12, .y = 7}, Pal().text);
    }
  };
  auto const t = std::make_shared<TipWidget>();
  t->text = src->tooltip;
  t->a11y.role = Role::ToolTip;
  const auto [winW, winH] = clientSize();
  Size const d = t->desired(Size{.w = winW, .h = winH});
  // Anchor to the source control, independent of the pointer's position inside it.
  Rect const anchor = src->tooltipAnchor();
  float const x = std::clamp(anchor.x + (anchor.w - d.w) / 2, 4.0f, std::max(4.0f, winW - d.w - 4));
  float y = anchor.y - d.h - 8;
  if (y < 4) y = anchor.y + anchor.h + 8;
  y = std::clamp(y, 4.0f, std::max(4.0f, winH - d.h - 4));
  t->arrange(Rect{.x = x, .y = y, .w = d.w, .h = d.h});
  m_tip = std::make_shared<Popup>();
  m_tip->w = t;
  m_tip->appear.animateTo(1, 120);
  requestFrame();
}

}  // namespace cr
