// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// One language as a wide, rounded row: its own name large, its English name small underneath. It is
// the tile in Settings (with an arrow) and an entry of the language list (with a tick when chosen).
#include "core/Anim.h"
#include "ui/Widget.h"
#include "util/I18n.h"

#include <functional>

namespace cr {

class LanguageRow : public Widget {
 public:
  enum class Look : unsigned char { Tile, Entry };
  LanguageRow(const vw::Language& language, Look look, std::function<void()> click);
  void setLanguage(const vw::Language& language);
  void setChosen(bool chosen);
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
  const vw::Language* m_language;
  Look m_look;
  std::function<void()> m_click;
  AnimatedFloat m_hover{0}, m_press{0}, m_chosen{0};
  bool m_isChosen = false, m_down = false, m_kbFocus = false;
};

}  // namespace cr
