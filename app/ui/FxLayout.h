// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include "ui/Panels.h"
#include "ui/PresetButton.h"

namespace cr {

// Measures natural control heights first; only the spectrum receives surplus height.
struct FxLayout {
  ColumnPage& page;
  Panel& visualCard;
  Panel& tempoCard;
  Panel& eqCard;
  Spectrum& spectrum;
  PresetRow& tempoRow;
  const std::vector<std::shared_ptr<PresetButton>>& tempoButtons;
  SliderRow& tempo;
  SliderRow& pitch;
  const std::vector<std::shared_ptr<Slider>>& bars;
  const std::vector<std::shared_ptr<Label>>& values;
  const std::vector<std::shared_ptr<Label>>& frequencies;
  void arrange(Rect r);
};

// Keeps the switch at the trailing edge and wraps only the presets when width requires it.
class FxEqHeader final : public Widget {
 public:
  FxEqHeader(std::shared_ptr<WrapRow> presets, std::shared_ptr<Switch> toggle);
  Size measure(Size avail) override;
  void arrange(Rect r) override;

 private:
  float presetWidth() const;
  bool inlinePresets(float availableWidth) const;
  std::shared_ptr<Stack> m_title;
  std::shared_ptr<WrapRow> m_presets;
  std::shared_ptr<Switch> m_toggle;
};

}  // namespace cr
