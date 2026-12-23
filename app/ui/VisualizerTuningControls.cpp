// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/VisualizerTuningControls.h"

#include <format>

namespace cr {
std::shared_ptr<SliderRow> MakeTuningRow(const std::wstring& name, double lo, double hi,
                                         double step, double def,
                                         std::function<std::wstring(double)> format,
                                         std::function<void(double)> change) {
  auto slider = std::make_shared<SliderRow>(L"", name, lo, hi, step, def, std::move(format),
                                            [change = std::move(change)](double v) {
                                              change(v);
                                              Widget::invalidateLayout();
                                            });
  slider->spacing = 0;
  auto const head = std::static_pointer_cast<Stack>(slider->children()[0]);
  head->spacing = 2;
  head->children()[0]->visible = false;
  auto const label = std::static_pointer_cast<Label>(head->children()[1]);
  label->style.size = 12;
  label->style.weight = 500;
  head->children()[2]->width = 18;
  head->children()[2]->height = 18;
  auto const value = std::static_pointer_cast<Label>(head->children().back());
  value->style.size = 12;
  value->width = 64;
  auto const input = std::static_pointer_cast<Slider>(slider->children()[1]);
  input->step = static_cast<float>(step / (hi - lo));
  input->height = 20;
  return slider;
}
}  // namespace cr
