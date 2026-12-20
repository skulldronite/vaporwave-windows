// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Holds one widget that opens and closes with an animation: the space grows from nothing to the
// widget's height, and shrinks back the same way. While closed it is not visible,
// so a stack around it adds no gap for it.
#include "core/Anim.h"
#include "ui/Widget.h"

namespace cr {

class Reveal : public Widget {
 public:
  explicit Reveal(std::shared_ptr<Widget> body);
  void setOpen(bool open, bool animate = true);
  [[nodiscard]] bool isOpen() const { return m_open; }
  // called on every tick: keeps `visible` right and says whether the layout still has to follow
  [[nodiscard]] bool update();
  // how much of the widget shows now, and its full height (for scrolling it into view)
  [[nodiscard]] float shownHeight() const { return m_full * m_t.value(); }
  Size measure(Size avail) override;
  float layoutPresence() const override { return m_t.value(); }
  void arrange(Rect r) override;
  void paint(Painter& p) override;

 private:
  AnimatedFloat m_t{0};
  float m_full = 0;
  bool m_open = false;
};

}  // namespace cr
