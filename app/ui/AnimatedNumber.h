// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

namespace cr {
// Native numeric readout. Values update immediately; slider motion is independent.
class AnimatedNumber : public Label {
 public:
  explicit AnimatedNumber(const TextStyle& style);
  bool plain = false;
  void setNumberText(std::wstring text, bool signSlot = false);
  void paint(Painter& painter) override;

 private:
  std::wstring m_next;
  bool m_signed = false;
};
}  // namespace cr
