// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Saving every setting and list to a file, and bringing such a file back.

#include "library/Backup.h"
#include "ui/Panels.h"

#include <functional>
#include <vector>

namespace cr {

void ShowBackUp();   // asks where to save, then saves
void ShowRestore();  // asks for a file, then whether to replace or merge

namespace backup_detail {

// A card to click. It brightens under the pointer and keeps an accent outline while chosen.
class ChoiceCard : public ClickPanel {
 public:
  ChoiceCard(const std::wstring& title, const std::wstring& detail);
  void setChosen(bool chosen);
  void paint(Painter& p) override;

 private:
  AnimatedFloat m_chosen{0};
};

// Asks about each setting both sides changed; `done` receives the answers.
void ShowConflicts(std::vector<vw::MergeConflict> conflicts,
                   std::function<void(const std::vector<vw::MergeConflict>&)> done);

}  // namespace backup_detail
}  // namespace cr
