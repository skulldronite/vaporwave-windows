// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

namespace cr {

// Headers stay in place while the selected body enters; only that body accepts input.
class TransitionPane final : public Widget {
 public:
  void selectBody(Widget* body, bool animate = true);
  void paint(Painter& painter) override;

 private:
  static void paintBody(Painter& painter, Widget& body, float opacity, float offset);
  Widget* m_current = nullptr;
  Widget* m_previous = nullptr;
  AnimatedFloat m_transition{1};
};

}  // namespace cr
