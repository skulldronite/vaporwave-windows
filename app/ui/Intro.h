// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/IntroOutline.h"
#include "ui/RowCache.h"

namespace cr {
// Owns no timer: destroying the window/tree cancels the intro and releases all lettering resources.
class Intro : public Widget {
 public:
  explicit Intro(std::shared_ptr<Widget> content);
  Size measure(Size avail) override;
  void arrange(Rect rect) override;
  void paint(Painter& painter) override;
  Widget* hitTest(Point point) override;
  bool pointer(const PointerEvent& event) override;
  bool key(const KeyEvent& event) override;
  bool active() const { return !m_finished; }
  void finish();

 private:
  bool build();
  void paintLettering(const Painter& painter, float seconds);
  RowCache m_letterCache;
  std::shared_ptr<Widget> m_content;
  intro_detail::Lettering m_word;
  double m_start = -1;
  bool m_built = false, m_finished = false;
};
}  // namespace cr
