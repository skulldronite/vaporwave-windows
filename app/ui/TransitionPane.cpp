// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TransitionPane.h"

namespace cr {

void TransitionPane::selectBody(Widget* body, bool animate) {
  if (!animate) {
    m_current = body;
    m_previous = nullptr;
    m_transition.set(1);
    invalidate();
    return;
  }
  if (body == m_current) return;
  m_previous = m_current;
  m_current = body;
  if (m_previous != nullptr && m_current != nullptr) {
    m_transition.set(0);
    m_transition.animateTo(1, 260);
  } else {
    m_transition.set(1);
  }
  invalidate();
}

void TransitionPane::paintBody(Painter& painter, Widget& body, float opacity, float offset) {
  if (opacity <= 0) return;
  Rect const bounds = body.bounds();
  painter.pushClip(bounds);
  painter.pushOpacity(opacity, bounds);
  painter.save();
  painter.translate(bounds.x + offset, bounds.y);
  body.paint(painter);
  painter.restore();
  painter.popOpacity();
  painter.popClip();
}

void TransitionPane::paint(Painter& painter) {
  float const t = m_transition.value();
  for (auto const& child : children()) {
    if (child.get() == m_current || child.get() == m_previous ||
        !child->visible || child->occluded)
      continue;
    painter.save();
    painter.translate(child->bounds().x, child->bounds().y);
    child->paint(painter);
    painter.restore();
  }
  if (m_previous != nullptr && t < 1) paintBody(painter, *m_previous, 1 - t, -10 * t);
  if (m_current != nullptr) paintBody(painter, *m_current, t, 10 * (1 - t));
  if (t >= 1) m_previous = nullptr;
}

}  // namespace cr
