// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Geometry and scroll helpers shared by the window's touch, controller and focus code.
#include "ui/Scroll.h"
#include "ui/Widget.h"

namespace cr::window_detail {
inline Rect WindowRect(Widget* w) {
  Point const p = w->toWindow({});
  return {.x = p.x, .y = p.y, .w = w->bounds().w, .h = w->bounds().h};
}
inline bool Within(Widget* w, Widget* root) {
  for (; w; w = w->parent()) if (w == root) return true;
  return false;
}
inline bool VisibleTarget(Widget* w, bool clip = true) {
  if (w->bounds().w <= 0 || w->bounds().h <= 0) return false;
  Rect const r = WindowRect(w);
  Point const center{r.x + r.w / 2, r.y + r.h / 2};
  for (auto* p = w; p; p = p->parent()) {
    if (!p->visible || !p->a11y.exposed || !p->a11y.enabled || p->occluded) return false;
    if (clip && dynamic_cast<ScrollView*>(p) && !WindowRect(p).contains(center)) return false;
  }
  return true;
}
inline ScrollView* NearestScroll(Widget* target) {
  for (auto* w = target; w; w = w->parent())
    if (auto* s = dynamic_cast<ScrollView*>(w); s && s->canScroll()) return s;
  return nullptr;
}
inline ScrollView* FirstScroll(Widget* w) {
  if (!w || !w->visible || !w->a11y.exposed || w->occluded) return nullptr;
  if (auto* s = dynamic_cast<ScrollView*>(w); s && s->canScroll()) return s;
  for (auto const& child : w->children()) if (auto* s = FirstScroll(child.get())) return s;
  return nullptr;
}
// The visible widget that confines focus (the full-screen player), or null.
inline Widget* FindFocusTrap(Widget* w) {
  if (!w || !w->visible || !w->a11y.exposed || w->occluded) return nullptr;
  Widget* found = w->focusTrap ? w : nullptr;
  for (auto const& child : w->children())
    if (auto* trap = FindFocusTrap(child.get())) found = trap;
  return found;
}
// The scroll view that can jump by letter: the focused one, else the first on screen.
inline ScrollView* LetterScroll(Widget* focus, Widget* root) {
  for (auto* w = focus; w; w = w->parent())
    if (auto* s = dynamic_cast<ScrollView*>(w); s && s->canScroll() && s->bubbleText) return s;
  std::vector<Widget*> pending{root};
  while (!pending.empty()) {
    Widget* w = pending.back();
    pending.pop_back();
    if (!w || !w->visible || !w->a11y.exposed || w->occluded) continue;
    if (auto* s = dynamic_cast<ScrollView*>(w); s && s->canScroll() && s->bubbleText) return s;
    for (auto it = w->children().rbegin(); it != w->children().rend(); ++it)
      pending.push_back(it->get());
  }
  return nullptr;
}
}  // namespace cr::window_detail
