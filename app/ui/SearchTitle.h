// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

#include <algorithm>

namespace cr {
class SearchTitle final : public Label {
 public:
  SearchTitle(const std::wstring& queryText, const TextStyle& textStyle)
      : Label(queryText, textStyle) {}
  void setQuery(const std::wstring& queryText) {
    if (queryText == this->text()) return;
    m_previous = this->text();
    m_prefix = 0;
    while (m_prefix < queryText.size() && m_prefix < m_previous.size() &&
           queryText[m_prefix] == m_previous[m_prefix])
      ++m_prefix;
    if ((m_prefix != 0u) && m_prefix < queryText.size() && queryText[m_prefix] >= 0xDC00 &&
        queryText[m_prefix] <= 0xDFFF)
      --m_prefix;
    Label::setText(queryText);
    m_motion.set(0.20f);
    m_motion.animateTo(1, 120, EaseLinear);
  }
  void paint(Painter& painter) override {
    float const t = m_motion.value();
    if (t >= 1) {
      Label::paint(painter);
      return;
    }
    auto const layout = painter.text().layout(text(), style, m_bounds.w, m_bounds.h);
    float x = 0, y = 0;
    DWRITE_HIT_TEST_METRICS hit{};
    layout->HitTestTextPosition(static_cast<UINT32>(m_prefix), FALSE, &x, &y, &hit);
    x = std::clamp(x - 1, 0.0f, m_bounds.w);
    painter.pushClip({.w = x, .h = m_bounds.h});
    Label::paint(painter);
    painter.popClip();
    painter.pushClip({.x = x, .w = m_bounds.w - x, .h = m_bounds.h});
    auto const old = painter.text().layout(m_previous, style, m_bounds.w, m_bounds.h);
    DWRITE_TEXT_METRICS before{}, after{};
    old->GetMetrics(&before);
    layout->GetMetrics(&after);
    float const end = std::clamp(
        std::max(before.widthIncludingTrailingWhitespace, after.widthIncludingTrailingWhitespace) +
            2,
        x, m_bounds.w);
    bool const deleting = text().size() < m_previous.size();
    float const edge = deleting ? end - (end - x) * t : x + (end - x) * t;
    // Old and new portions are disjoint: glyphs stay fixed, fully opaque and at full size.
    painter.pushClip(
        {.x = deleting ? x : edge, .w = deleting ? edge - x : m_bounds.w - edge, .h = m_bounds.h});
    painter.drawText(old.Get(), {}, Pal().text);
    painter.popClip();
    painter.pushClip(
        {.x = deleting ? edge : x, .w = deleting ? m_bounds.w - edge : edge - x, .h = m_bounds.h});
    painter.drawText(layout.Get(), {}, Pal().text);
    painter.popClip();
    painter.popClip();
    invalidate();
  }

 private:
  std::wstring m_previous;
  size_t m_prefix = 0;
  AnimatedFloat m_motion{1};
};
}  // namespace cr
