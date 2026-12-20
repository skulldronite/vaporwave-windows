#pragma once
#include "ui/Widget.h"

namespace cr {
// Native numeric readout. Values update immediately; slider motion is independent.
class AnimatedNumber : public Label {
 public:
  explicit AnimatedNumber(TextStyle style);
  bool plain = false;
  void setNumberText(std::wstring text, bool signSlot = false);
  void paint(Painter& painter) override;

 private:
  std::wstring m_next;
  bool m_signed = false;
};
}  // namespace cr
