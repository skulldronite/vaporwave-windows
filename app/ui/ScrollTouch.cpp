// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// ScrollView: finger access to the scroll bar and the letter stops used for jumping by letter.
#include "ui/Scroll.h"

#include <algorithm>

namespace cr {
bool ScrollView::touchBarHit(Point local) const {
  Rect const t = thumbRect();
  if (t.h <= 0 || local.x < 0 || local.x > m_bounds.w || local.y < 0 || local.y > m_bounds.h)
    return false;
  if (local.x >= m_bounds.w - 16) return true;  // the gutter, exactly as for a mouse
  bool const showing = m_dragging || m_bar.value() > 0.2f;
  return showing && local.x >= m_bounds.w - 40 && local.y >= t.y - 16 && local.y <= t.y + t.h + 16;
}

std::vector<ScrollLabelStop> ScrollView::labelStops() const {
  std::vector<ScrollLabelStop> stops;
  if (!bubbleText) return stops;
  // The final labels sit in the last screenful, which the top of the view never reaches.
  float const end = maxOffset() + m_bounds.h;
  float const step = std::max(12.0f, end / 20000.0f);
  std::wstring previous;
  float before = 0;
  for (float y = 0;; y = std::min(y + step, end)) {
    std::wstring const label = bubbleText(y);
    if (!label.empty() && label != previous) {
      float low = before, high = y;  // narrow down the row where the label first appears
      while (high - low > 1) {
        float const middle = (low + high) / 2;
        (bubbleText(middle) == label ? high : low) = middle;
      }
      stops.push_back({.label = label, .offset = std::min(high, maxOffset())});
      previous = label;
    }
    before = y;
    if (y >= end) break;
  }
  return stops;
}
}  // namespace cr
