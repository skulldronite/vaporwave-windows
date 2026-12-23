// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/TrackSortControls.h"

#include <optional>

namespace cr {
std::shared_ptr<Button> MakeTrackPlayButton(std::function<void()> action);
class TrackToolbar : public Stack {
 public:
  TrackToolbar(std::wstring naturalName, bool naturalAscending, std::function<void()> changed,
               const std::function<void(bool)>& play);
  std::vector<int> ordered(const std::vector<int>& tracks) const;
  void orderPlaylist(std::vector<int>& tracks, std::vector<size_t>& positions) const;
  void chooseSort(std::optional<TrackSort> key, bool ascending);
  void setAvailable(bool available);
  bool naturalOrder() const { return !m_sort && m_ascending == m_naturalAscending; }
  void paint(Painter& painter) override;

 private:
  void refresh();
  void menu();
  std::wstring m_naturalName;
  bool m_naturalAscending, m_ascending;
  std::optional<TrackSort> m_sort;
  std::function<void()> m_changed;
  std::shared_ptr<Button> m_sortButton, m_direction, m_shuffle, m_play;
};
}  // namespace cr
