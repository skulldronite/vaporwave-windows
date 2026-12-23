// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "gfx/Image.h"
#include "ui/Panels.h"

#include <algorithm>

namespace cr::art_detail {
// ---- a modal card with a title
class ModalCard : public Stack {
 public:
  ModalCard(const std::wstring& title, float width) : Stack(true) {
    a11y.role = Role::Pane;
    a11y.name = title;
    padding = Insets(24, 22, 24, 20);
    spacing = 14;
    cross = Align::Stretch;
    this->width = width;
    TextStyle t;
    t.size = 20;
    t.weight = 700;
    t.trim = false;
    add(std::make_shared<Label>(title, t));
  }
  Size measure(Size avail) override {
    // Wrapped text must be measured at the card width, not the window width.
    if (width >= 0) avail.w = std::min(avail.w, width);
    return Stack::measure(avail);
  }
  void paint(Painter& p) override {
    Rect const r = localBounds();
    p.fillRound(r, 22, Pal().container);
    p.strokeRound(r, 22, 1, WithAlpha(Pal().outlineVar, 0.8f));
    paintChildren(p);
  }
  bool pointer(const PointerEvent& e) override {
    return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  }
};

inline std::shared_ptr<Stack> ButtonRow(const std::vector<std::shared_ptr<Button>>& buttons) {
  auto row = std::make_shared<Stack>(false);
  row->spacing = 8;
  row->centerMain = false;
  auto const sp = std::make_shared<Spacer>(0.0f, 0.0f, 1.0f);
  row->add(sp);
  for (auto const& b : buttons)
    row->add(b);
  return row;
}

void ShowCropper(uint64_t pid, const std::wstring& file);
void ShowImageCropper(const std::wstring& file,
                      std::function<void(const DecodedImage&, float, float, float)> use,
                      std::function<void()> cancel);
}  // namespace cr::art_detail
