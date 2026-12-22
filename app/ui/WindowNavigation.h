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
}  // namespace cr::window_detail
