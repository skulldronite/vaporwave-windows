// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Panels.h"

namespace cr {

std::shared_ptr<Panel> MakeVisualizerCard(std::shared_ptr<Spectrum> spectrum,
                                          std::function<void()> toggle);

class FxExpansion {
 public:
  explicit FxExpansion(Panel& card);
  void toggle();
  static void prepare(const ColumnPage& page);
  void arrange(ColumnPage& page, Rect bounds);
  void paint(const ColumnPage& page, Painter& painter);
  Widget* hitTest(Point point);
  [[nodiscard]] float amount() const { return m_t.value(); }

 private:
  Panel& m_card;
  AnimatedFloat m_t{0};
  Rect m_frame;
  float m_arranged = -1;
};

}  // namespace cr
