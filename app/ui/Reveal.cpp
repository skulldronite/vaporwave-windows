// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Reveal.h"

#include "gfx/LagLog.h"

#include <cmath>

namespace cr {

namespace {
constexpr float kRoom = 6;  // under the content, so its last pixels are not cut by the clip
}  // namespace

Reveal::Reveal(std::shared_ptr<Widget> body) {
  add(std::move(body));
  visible = false;
}

void Reveal::setOpen(bool open, bool animate) {
  if (animate && m_open == open) return;
  m_open = open;
  if (animate)
    m_t.animateTo(open ? 1.0f : 0.0f, 280);
  else
    m_t.set(open ? 1.0f : 0.0f);
  visible = m_open || m_t.value() > 0.001f;
  invalidateLayout();
}

bool Reveal::update() {
  bool const shown = m_open || m_t.value() > 0.001f;
  bool const changed = shown != visible;
  visible = shown;
  return m_t.moving() || changed;
}

Size Reveal::measure(Size avail) {
  m_full = m_kids[0]->desired(avail).h + kRoom;
  return Size{.w = avail.w, .h = m_full * m_t.value()};
}

void Reveal::arrange(Rect r) {
  m_bounds = r;
  m_kids[0]->arrange(Rect{.x = 0, .y = 0, .w = r.w, .h = m_full});
}

void Reveal::paint(Painter& p) {
  // Height follows the animation clock on every rendered frame, rather than the 33 ms UI tick.
  if (m_t.moving() || std::abs(m_bounds.h - shownHeight()) > 0.01f) invalidateLayout();
  float const t = m_t.value();
  if (t <= 0.001f) return;
  if (m_t.moving()) lag::Note("picker reveal height {:.2f}", m_full * t);
  p.pushClip(localBounds());
  paintChildren(p);
  p.popClip();
}

}  // namespace cr
