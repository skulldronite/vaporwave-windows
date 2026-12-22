// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/WindowInternal.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/WindowNavigation.h"
#include <cmath>
#include <limits>

namespace cr {
using window_detail::NearestScroll;
using window_detail::VisibleTarget;
using window_detail::Within;
using window_detail::WindowRect;

Widget* Window::navRoot() const {
  if (!m_popups.empty()) return m_popups.back()->w.get();
  Widget* const trap = window_detail::FindFocusTrap(m_root.get());
  return trap ? trap : m_root.get();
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
  Widget* root = navRoot();
  if (!root) return;
  std::vector<Widget*> all;
  window_detail::CollectFocusable(root, all);
  std::vector<Widget*> candidates;
  std::vector<Rect> rects;
  for (auto* w : all) if (VisibleTarget(w, false) && w != m_focus) {
    candidates.push_back(w); rects.push_back(WindowRect(w));
  }
  // Lost focus (hidden, removed, or outside the allowed area) is recovered by any direction.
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
} // namespace cr
