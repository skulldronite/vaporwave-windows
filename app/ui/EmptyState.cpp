#include "ui/EmptyState.h"

#include "ui/Automation.h"

#include <algorithm>

namespace cr {

void SetPageSectionVisible(Widget& section, bool visible) {
  if (section.visible == visible) return;
  if (!visible) {
    for (const Widget* focused = H()->focus(); focused != nullptr; focused = focused->parent()) {
      if (focused == &section) {
        H()->setFocus(nullptr);
        break;
      }
    }
  }
  section.visible = visible;
  Widget::invalidateLayout();
  UiaStructureChanged();
}

EmptyState::EmptyState(const wchar_t* glyph, const std::wstring& title, const std::wstring& message,
                       const std::vector<std::shared_ptr<Widget>>& actions) {
  flex = 1;
  TextStyle iconStyle;
  iconStyle.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                      : L"Segoe MDL2 Assets";
  iconStyle.size = 52;
  iconStyle.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  TextStyle titleStyle;
  titleStyle.size = 20;
  titleStyle.weight = 650;
  titleStyle.trim = false;
  titleStyle.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  TextStyle messageStyle;
  messageStyle.size = 14;
  messageStyle.trim = false;
  messageStyle.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  m_glyph = std::make_shared<Label>(glyph, iconStyle, true);
  m_title = std::make_shared<Label>(title, titleStyle);
  m_message = std::make_shared<Label>(message, messageStyle, true);
  m_column = std::make_shared<Stack>(true);
  m_column->spacing = 12;
  m_column->cross = Align::Stretch;
  m_column->add(m_glyph);
  m_column->add(m_title);
  m_column->add(m_message);
  m_actions = std::make_shared<Stack>(false);
  m_actions->spacing = 10;
  m_actions->centerMain = true;
  m_actions->cross = Align::Center;
  m_actions->margin.t = 4;
  m_actions->visible = !actions.empty();
  for (auto const& action : actions)
    m_actions->add(action);
  m_column->add(m_actions);
  add(m_column);
}

void EmptyState::setContent(const wchar_t* glyph, const std::wstring& title,
                            const std::wstring& message) {
  m_glyph->setText(glyph);
  m_title->setText(title);
  m_message->setText(message);
}

void EmptyState::setActionsVisible(bool showActions) {
  SetPageSectionVisible(*m_actions, showActions && !m_actions->children().empty());
}

void EmptyState::arrange(Rect r) {
  m_bounds = r;
  float const textWidth = std::min(420.0f, std::max(1.0f, r.w - 40));
  Size const size = m_column->desired(Size{.w = textWidth, .h = r.h});
  m_column->arrange(Rect{.x = (r.w - textWidth) / 2,
                         .y = std::max(8.0f, (r.h - size.h) / 2),
                         .w = textWidth,
                         .h = size.h});
}

}  // namespace cr
