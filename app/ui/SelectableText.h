// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

namespace cr {
// Read-only metadata: mouse selection, Ctrl+A and Ctrl+C, without native windows above the scroll
// clipping.
class SelectableText : public Label {
 public:
  explicit SelectableText(std::wstring text);
  void setContent(std::wstring text);
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  bool key(const KeyEvent& e) override;
  void hover(bool on) override;
  void focusChanged(bool focused) override;
  std::function<void()> onFocus;

 private:
  ComPtr<IDWriteTextLayout> layout() const;
  UINT32 positionAt(Point point) const;
  UINT32 m_anchor = 0, m_end = 0;
  bool m_selecting = false, m_focused = false;
};
}  // namespace cr
