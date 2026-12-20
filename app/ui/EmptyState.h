// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

namespace cr {

// Switch a page section without leaving keyboard focus in content that is now hidden.
void SetPageSectionVisible(Widget& section, bool visible);

class EmptyState : public Widget {
 public:
  EmptyState(const wchar_t* glyph, const std::wstring& title, const std::wstring& message,
             const std::vector<std::shared_ptr<Widget>>& actions = {});
  void setContent(const wchar_t* glyph, const std::wstring& title, const std::wstring& message);
  void setActionsVisible(bool showActions);
  void arrange(Rect r) override;
  void fadeIn();
  void setSearchReveal(float progress);  // Optional drawn magnifier for animated search states.
  void paint(Painter& painter) override;

 private:
  std::shared_ptr<Stack> m_column, m_actions;
  std::shared_ptr<Label> m_glyph, m_title, m_message;
  AnimatedFloat m_alpha{1};
  float m_searchReveal = -1;
};

}  // namespace cr
