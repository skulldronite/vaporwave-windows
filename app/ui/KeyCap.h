// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A keyboard key drawn as a key: a rounded cap with a lip underneath. In Settings it only shows a
// shortcut; in the shortcut editor it is a button (click to change the key) with a small round
// badge in its corner, shown while the pointer or the keyboard focus is on it, that removes the
// key.
#include "core/Anim.h"
#include "ui/Widget.h"

#include <functional>
#include <string>

namespace cr {

class KeyCap : public Widget {
 public:
  explicit KeyCap(std::wstring label);
  void setLabel(std::wstring label);
  // makes the cap a button; `remove` (optional) adds the corner badge
  void activate(std::function<void()> click, std::function<void()> remove = nullptr);
  bool dashed = false;  // an empty slot ("+ Add key") instead of a key
  // sits level with caps that have the corner badge, though it has none itself
  bool reserveBadge = false;
  void setSelected(bool selected);  // the key that is waiting to be changed

  Size measure(Size) override;
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  bool key(const KeyEvent& e) override;
  void focusChanged(bool focused) override;
  bool invokable() const override { return m_click != nullptr; }
  void invoke() override {
    if (m_click) m_click();
  }

 private:
  [[nodiscard]] Rect capRect() const;
  [[nodiscard]] Rect badgeRect() const;
  [[nodiscard]] bool badgeShown() const { return m_remove != nullptr && m_badge.value() > 0.3f; }
  void showBadge(bool shown);

  std::wstring m_label;
  std::function<void()> m_click, m_remove;
  AnimatedFloat m_hover{0}, m_badge{0};
  ComPtr<ID2D1StrokeStyle> m_dash;
  bool m_over = false, m_kbFocus = false, m_overBadge = false, m_selected = false;
  int m_down = 0;  // 1: pressed on the cap, 2: on the badge
};

}  // namespace cr
