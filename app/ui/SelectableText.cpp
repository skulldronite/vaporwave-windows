// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SelectableText.h"

#include "ui/Clipboard.h"
#include "util/I18n.h"

#include <algorithm>

namespace cr {
namespace {
TextStyle MetadataStyle() {
  TextStyle style;
  style.size = 14;
  style.trim = false;
  return style;
}
}  // namespace
SelectableText::SelectableText(std::wstring text) : Label(std::move(text), MetadataStyle()) {
  focusable = true;
  a11y.description = Tr(L"Selectable text. Drag to select, Ctrl+A to select all, Ctrl+C to copy.");
}
void SelectableText::setContent(std::wstring text) {
  if (m_selecting) H()->capture(nullptr);
  m_selecting = false;
  m_anchor = m_end = 0;
  setText(std::move(text));
}
ComPtr<IDWriteTextLayout> SelectableText::layout() const {
  return H()->text().layout(text(), style, std::max(1.0f, bounds().w));
}
UINT32 SelectableText::positionAt(Point point) const {
  BOOL trailing = FALSE, inside = FALSE;
  DWRITE_HIT_TEST_METRICS hit{};
  auto const value = layout();
  if (value == nullptr) return 0;
  if (FAILED(value->HitTestPoint(point.x, point.y, &trailing, &inside, &hit))) return 0;
  return hit.textPosition + (trailing != FALSE ? hit.length : 0);
}
void SelectableText::paint(Painter& p) {
  auto const value = layout();
  if (value == nullptr) return;
  UINT32 const first = std::min(m_anchor, m_end), length = std::max(m_anchor, m_end) - first;
  if (length > 0) {
    UINT32 count = 0;
    value->HitTestTextRange(first, length, 0, 0, nullptr, 0, &count);
    std::vector<DWRITE_HIT_TEST_METRICS> metrics(count);
    if (SUCCEEDED(value->HitTestTextRange(first, length, 0, 0, metrics.data(), count, &count))) {
      for (auto const& hit : metrics)
        p.fillRect(Rect{.x = hit.left, .y = hit.top, .w = hit.width, .h = hit.height},
                   Pal().primarySoft);
    }
  }
  p.drawText(value.Get(), Point{}, Pal().text);
  if (m_focused && H()->focusVisible()) p.strokeRound(localBounds(), 2, 1, Pal().primary);
}
bool SelectableText::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Down && e.button == 1) {
    H()->setFocus(this);
    m_anchor = m_end = positionAt(e.pos);
    m_selecting = true;
    H()->capture(this);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Move && m_selecting) {
    m_end = positionAt(e.pos);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && m_selecting) {
    m_end = positionAt(e.pos);
    m_selecting = false;
    H()->capture(nullptr);
    invalidate();
    return true;
  }
  return false;
}
bool SelectableText::key(const KeyEvent& e) {
  if (e.ctrl && e.vk == 'A') {
    m_anchor = 0;
    m_end = static_cast<UINT32>(text().size());
    invalidate();
    return true;
  }
  if (e.ctrl && e.vk == 'C') {
    UINT32 const first = std::min(m_anchor, m_end), length = std::max(m_anchor, m_end) - first;
    if (length > 0 && !CopyTextToClipboard(text().substr(first, length)))
      H()->showToast(Tr(L"Could not copy text"));
    return true;
  }
  if (!e.ctrl && !e.alt && !e.shift && (e.vk == VK_UP || e.vk == VK_DOWN)) return false;
  return e.vk != VK_ESCAPE;
}
void SelectableText::hover(bool on) {
  H()->setCursor(on ? IDC_IBEAM : IDC_ARROW);
}
void SelectableText::focusChanged(bool focused) {
  m_focused = focused;
  if (focused && onFocus) onFocus();
  invalidate();
}
}  // namespace cr
