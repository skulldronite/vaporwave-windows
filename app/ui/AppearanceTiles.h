// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A tile of the Settings > Appearance card: a small picture of the app in one theme (System shows
// the light and the dark one side by side), drawn in that theme's real colours, with its name
// below.
#include "core/Anim.h"
#include "ui/Widget.h"

#include <functional>
#include <string>

namespace cr {

class ThemeTile : public Widget {
 public:
  enum class Look : std::uint8_t { System, Light, Dark };
  static constexpr float kHeight = 112;

  ThemeTile(std::wstring label, Look look, std::function<void()> click);
  // the colours the pictures are drawn in (the light and the dark theme as they are set up now)
  void setPalettes(const Palette& light, const Palette& dark) {
    m_light = light;
    m_dark = dark;
    invalidate();
  }
  void setChosen(bool chosen);
  Size measure(Size avail) override { return Size{.w = avail.w, .h = kHeight}; }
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
  static void PaintMock(Painter& p, Rect r, const Palette& pal);
  std::wstring m_label;
  Look m_look;
  std::function<void()> m_click;
  Palette m_light, m_dark;
  AnimatedFloat m_hover{0}, m_press{0}, m_chosen{0};
  bool m_isChosen = false, m_down = false, m_kbFocus = false;
};

}  // namespace cr
