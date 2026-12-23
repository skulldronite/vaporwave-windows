// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Controls.h"
#include "util/I18n.h"

namespace cr {
// A document with a plus for a new copy, or an outward arrow for Export Audio.
class ExportFileButton : public IconButton {
 public:
  ExportFileButton(bool copy, std::function<void()> click)
      : IconButton(L"", 20, 32, std::move(click)), m_copy(copy) {
    a11y.name = tooltip = copy ? Tr(L"Save New Copy") : Tr(L"Export Audio");
  }

 protected:
  void paintGlyph(Painter& p, Rect r, Color ink) override {
    float const x = (r.w - 22) / 2, y = (r.h - 22) / 2;
    p.strokeRound({.x = x + 2, .y = y + 1, .w = 13, .h = 19}, 2, 1.5f, ink);
    p.fillRect({.x = x + 6, .y = y + 6, .w = 6, .h = 1.5f}, ink);
    p.fillRect({.x = x + 6, .y = y + 10, .w = 4, .h = 1.5f}, ink);
    p.fillRound({.x = x + 11, .y = y + 11, .w = 12, .h = 12}, 3, Pal().container);
    if (m_copy) {
      p.fillRect({.x = x + 12, .y = y + 16, .w = 10, .h = 1.5f}, ink);
      p.fillRect({.x = x + 16, .y = y + 12, .w = 1.5f, .h = 10}, ink);
    } else {
      p.fillRect({.x = x + 12, .y = y + 16, .w = 9, .h = 1.5f}, ink);
      TextStyle style;
      style.size = 18;
      auto const arrow = p.text().layout(L"›", style, 12);
      p.drawText(arrow.Get(), {.x = x + 17, .y = y + 5}, ink);
    }
  }

 private:
  bool m_copy;
};
}  // namespace cr
