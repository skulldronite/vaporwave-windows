#pragma once
#include "core/App.h"
#include "ui/Controls.h"

namespace cr {
// Shared chip and direction capsule for song sorting; state belongs to the hosting page.
class TrackSortButton : public Button {
 public:
  TrackSortButton(std::function<void()> click, bool direction);
  void paint(Painter& p) override;

 private:
  bool m_direction;
};
void UpdateTrackSortButtons(Button& chip, Button& direction, TrackSort key, bool ascending);
void UpdateSortButtons(Button& chip, Button& direction, const std::wstring& name,
                       const std::wstring& order, bool ascending);
void ShowTrackSortMenu(const Button& anchor, TrackSort selected,
                       const std::function<void(TrackSort)>& choose);
}  // namespace cr
