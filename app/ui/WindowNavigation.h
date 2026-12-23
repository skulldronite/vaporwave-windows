// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Geometry and scroll helpers shared by the window's touch, controller and focus code.
#include "ui/FirstFound.h"
#include "ui/Scroll.h"
#include "ui/Widget.h"

#include <algorithm>
#include <iterator>
#include <ranges>

namespace cr::window_detail {
inline Rect WindowRect(Widget const* w) {
  Point const p = w->toWindow({});
  return {.x = p.x, .y = p.y, .w = w->bounds().w, .h = w->bounds().h};
}
inline bool Within(Widget const* w, Widget const* root) {
  for (; w != nullptr; w = w->parent())
    if (w == root) return true;
  return false;
}
inline bool VisibleTarget(Widget* w, bool clip = true) {
  if (w->bounds().w <= 0 || w->bounds().h <= 0) return false;
  Rect const r = WindowRect(w);
  Point const center{.x = r.x + r.w / 2, .y = r.y + r.h / 2};
  for (auto* p = w; p != nullptr; p = p->parent()) {
    if (!p->visible || !p->a11y.exposed || !p->a11y.enabled || p->occluded) return false;
    if (clip && (dynamic_cast<ScrollView*>(p) != nullptr) && !WindowRect(p).contains(center))
      return false;
  }
  return true;
}
inline ScrollView* NearestScroll(Widget* target) {
  for (auto* w = target; w != nullptr; w = w->parent())
    if (auto* s = dynamic_cast<ScrollView*>(w); (s != nullptr) && s->canScroll()) return s;
  return nullptr;
}
inline ScrollView* FirstScroll(Widget* w) {
  if ((w == nullptr) || !w->visible || !w->a11y.exposed || w->occluded) return nullptr;
  if (auto* s = dynamic_cast<ScrollView*>(w); (s != nullptr) && s->canScroll()) return s;
  return cr::FirstFound(w->children(), [&](auto const& child) { return FirstScroll(child.get()); });
}
// The visible widget that confines focus (the full-screen player), or null.
inline Widget* FindFocusTrap(Widget* w) {
  if ((w == nullptr) || !w->visible || !w->a11y.exposed || w->occluded) return nullptr;
  Widget* found = w->focusTrap ? w : nullptr;
  for (auto const& child : w->children())
    if (auto* trap = FindFocusTrap(child.get())) found = trap;
  return found;
}
// The scroll view that can jump by letter: the focused one, else the first on screen.
inline ScrollView* LetterScroll(Widget* focus, Widget* root) {
  for (auto* w = focus; w != nullptr; w = w->parent())
    if (auto* s = dynamic_cast<ScrollView*>(w); (s != nullptr) && s->canScroll() && s->bubbleText)
      return s;
  std::vector<Widget*> pending{root};
  while (!pending.empty()) {
    Widget* w = pending.back();
    pending.pop_back();
    if ((w == nullptr) || !w->visible || !w->a11y.exposed || w->occluded) continue;
    if (auto* s = dynamic_cast<ScrollView*>(w); (s != nullptr) && s->canScroll() && s->bubbleText)
      return s;
    std::ranges::transform(std::views::reverse(w->children()), std::back_inserter(pending),
                           [](auto const& child) { return child.get(); });
  }
  return nullptr;
}
}  // namespace cr::window_detail
