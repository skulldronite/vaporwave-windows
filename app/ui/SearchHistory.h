// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

namespace cr {

// An in-tree dropdown: its pointer targets leave the native search edit focused.
class SearchHistory : public Stack {
 public:
  SearchHistory();
  void setOpen(bool open);
  void refresh(const std::vector<std::string>& history);
  void paint(Painter& p) override;
  Widget* hitTest(Point local) override;
  std::function<void(const std::string&)> onPick, onRemove;

 private:
  std::vector<std::string> m_shown;
  AnimatedFloat m_opening{0};
  bool m_open = false;
};

}  // namespace cr
