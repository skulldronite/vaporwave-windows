// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The tempo presets of FX Studio: rounded tiles of one height, side by side in one row with equal
// widths (they never wrap); the chosen preset has an accent outline and a soft accent fill.
#include "core/Anim.h"
#include "ui/Widget.h"

#include <functional>
#include <string>

namespace cr {

class PresetButton : public Widget {
 public:
  PresetButton(std::wstring label, std::function<void()> click);
  void setActive(bool active);
  void setLabel(std::wstring label) {
    if (m_label == label) return;
    m_label = std::move(label);
    a11y.name = m_label;
    invalidateLayout();
  }
  void setCompact(bool compact);  // a lower tile with smaller text
  void setDot(Color c);           // a colour dot in front of the label
  int inactiveWeight = 650;
  Size measure(Size avail) override;
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  bool key(const KeyEvent& e) override;
  void focusChanged(bool focused) override;
  bool invokable() const override { return true; }
  void invoke() override { fire(); }

 private:
  void fire() const {
    if (m_click) m_click();
  }
  std::wstring m_label;
  std::function<void()> m_click;
  AnimatedFloat m_hover{0}, m_press{0}, m_chosen{0};
  Color m_dot{.r = -1, .g = 0, .b = 0, .a = 1};  // r < 0: no dot
  bool m_active = false, m_compact = false, m_down = false, m_kbFocus = false;
};

// buttons side by side in one row, all the same width
class PresetRow : public Widget {
 public:
  float gap = 6;
  float rowHeight = 40;
  Size measure(Size avail) override { return Size{.w = avail.w, .h = rowHeight}; }
  void arrange(Rect r) override;
};

}  // namespace cr
