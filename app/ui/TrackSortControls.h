// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "core/App.h"
#include "ui/Controls.h"

namespace cr {
// Shared chip and direction capsule for song sorting; state belongs to the hosting page.
class TrackSortButton : public Button {
 public:
  TrackSortButton(std::function<void()> click, bool direction);
  void paint(Painter& p) override;
  Size measure(Size available) override;
  void setOrder(const std::wstring& text, bool ascending);

 private:
  bool m_direction;
  bool m_ascending = true;
  std::wstring m_order, m_previous;
  AnimatedFloat m_change{1}, m_width{0}, m_arrow{0};
};
void UpdateTrackSortButtons(Button& chip, Button& direction, TrackSort key, bool ascending);
void UpdateSortButtons(Button& chip, Button& direction, const std::wstring& name,
                       const std::wstring& order, bool ascending);
void ShowTrackSortMenu(const Button& anchor, TrackSort selected,
                       const std::function<void(TrackSort)>& choose);
}  // namespace cr
