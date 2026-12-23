// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/ExportDialog.h"

#include <algorithm>

namespace cr {
Size ExportDialog::measure(Size avail) {
  // Fit expanded trimming and saved-copy controls, while fully covering Track Info.
  // Reveals do not resize the modal.
  return {.w = std::min(1120.0f, avail.w - 32), .h = std::min(586.0f, avail.h - 32)};
}
void ExportDialog::arrange(Rect rect) {
  m_bounds = rect;
  m_title->arrange({.x = 24, .y = 18, .w = rect.w - 260, .h = 28});
  m_close->arrange({.x = rect.w - 48, .y = 16, .w = 32, .h = 32});
  float const left = (rect.w - 72) * .56f;
  m_content->arrange({.x = 24, .y = 60, .w = left, .h = rect.h - 106});
  m_processing->arrange({.x = left + 48, .y = 60, .w = rect.w - left - 72, .h = rect.h - 84});
  m_save->arrange({.x = rect.w - 84, .y = 16, .w = 32, .h = 32});
  m_cancel->arrange({.x = rect.w - 200, .y = 17, .w = 108, .h = 30});
  m_show->arrange({.x = rect.w - 120, .y = 16, .w = 32, .h = 32});
  m_status->arrange({.x = 24, .y = rect.h - 42, .w = left, .h = 30});
}
void ExportDialog::paint(Painter& painter) {
  poll();
  if ((static_cast<unsigned>(m_trimReveal->update()) |
       static_cast<unsigned>(m_loopReveal->update()) |
       static_cast<unsigned>(m_copyReveal->update())) != 0)
    invalidateLayout();
  if (!m_cancelPresence.moving() && m_cancelPresence.value() == 0) m_cancel->visible = false;
  painter.fillRound(localBounds(), 22, Pal().container);
  painter.strokeRound(localBounds(), 22, 1, Pal().outlineVar);
  for (auto const& child : children()) {
    if (!child->visible) continue;
    float alpha = 1;
    if (child == m_cancel)
      alpha = m_cancelPresence.value();
    else if (child == m_show)
      alpha = m_showPresence.value() * (1 - m_cancelPresence.value());
    painter.save();
    painter.translate(child->bounds().x, child->bounds().y);
    painter.pushOpacity(alpha, child->localBounds().inflated(4));
    child->paint(painter);
    painter.popOpacity();
    painter.restore();
  }
  if (m_cancelPresence.moving() || m_showPresence.moving()) invalidate();
}
bool ExportDialog::pointer(const PointerEvent& event) {
  return event.type == PointerEvent::Down || event.type == PointerEvent::Up;
}
Widget* ExportDialog::hitTest(Point local) {
  auto* target = Widget::hitTest(local);
  if (target == m_show.get() && m_busy) return m_cancel.get();
  if (m_busy) {
    for (auto const* node = target; node != nullptr; node = node->parent()) {
      if (node == m_previewRow.get()) return target;
      if (node == m_editable.get() || node == m_processing.get()) return this;
    }
  }
  return target;
}
}  // namespace cr
