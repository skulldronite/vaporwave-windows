// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AnimatedNumber.h"

#include <algorithm>

namespace cr {
AnimatedNumber::AnimatedNumber(const TextStyle& style) : Label(L"", style) {}
void AnimatedNumber::setNumberText(std::wstring text, bool signSlot) {
  if (text == m_next && signSlot == m_signed) return;
  m_next = std::move(text);
  m_signed = signSlot;
  setTextNoLayout(m_next);
  invalidate();
}
void AnimatedNumber::paint(Painter& painter) {
  if (plain) {
    Label::paint(painter);
    return;
  }
  Color ink = dim ? Pal().textDim : Pal().text;
  if (accent) ink = Pal().primary;
  auto number = m_next;
  std::wstring sign;
  if (m_signed && !number.empty() && (number.front() == L'+' || number.front() == L'-')) {
    sign = number.substr(0, 1);
    number.erase(0, 1);
  }
  auto textStyle = style;
  if (m_signed) textStyle.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  auto const r = localBounds();
  auto const layout =
      painter.text().layout(number, textStyle, std::max(1.f, r.w), std::max(1.f, r.h));
  if (layout == nullptr) return;
  painter.drawText(layout.Get(), {.x = r.x, .y = r.y}, ink);
  if (sign.empty()) return;
  DWRITE_TEXT_METRICS numeric{};
  layout->GetMetrics(&numeric);
  textStyle.align = DWRITE_TEXT_ALIGNMENT_LEADING;
  textStyle.trim = false;
  auto const glyph = painter.text().layout(sign, textStyle, std::max(1.f, r.w), std::max(1.f, r.h));
  if (glyph == nullptr) return;
  DWRITE_TEXT_METRICS mark{};
  glyph->GetMetrics(&mark);
  painter.drawText(glyph.Get(), {.x = r.x + numeric.left - mark.width - 1.5f, .y = r.y}, ink);
}
}  // namespace cr
