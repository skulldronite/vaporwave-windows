// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/PresetButton.h"
namespace cr {
// Exporter choices animate their selected fill without affecting shared FX controls.
class ExportChoices : public Stack {
 public:
  ExportChoices(const std::vector<std::wstring>& names, std::function<void(int)> pick)
      : Stack(false) {
    spacing = 6; cross = Align::Center;
    for (size_t i = 0; i < names.size(); ++i) {
      auto b = std::make_shared<PresetButton>(names[i], [this, i, pick] {
        select(static_cast<int>(i)); pick(static_cast<int>(i));
      });
      b->setCompact(true); b->width = names.size() == 2 ? 82.0f : i == 0 ? 94.0f : 82.0f; b->height = 36;
      add(b); m_buttons.push_back(b);
    }
  }
  void select(int i) {
    for (size_t k = 0; k < m_buttons.size(); ++k)
      m_buttons[k]->setActive(static_cast<int>(k) == i);
  }
 private:
  std::vector<std::shared_ptr<PresetButton>> m_buttons;
};
}
