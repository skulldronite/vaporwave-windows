// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/EmptyState.h"

#include "ui/Automation.h"

#include <algorithm>
#include <cmath>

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

void EmptyState::fadeIn() {
  m_alpha.set(0);
  m_alpha.animateTo(1, 220);
  invalidate();
}
void EmptyState::setSearchReveal(float progress) {
  m_searchReveal = std::clamp(progress, 0.0f, 1.0f);
  m_glyph->occluded = true;  // Keep its normal layout and accessibility, replace only its ink.
}
void EmptyState::paint(Painter& painter) {
  bool const fade = m_alpha.moving();
  if (fade) painter.pushOpacity(m_alpha.value(), localBounds());
  paintChildren(painter);
  if (m_searchReveal >= 0) {
    auto const column = m_column->bounds(), glyph = m_glyph->bounds();
    float const x = column.x + glyph.x + glyph.w / 2 - 4;
    float const y = column.y + glyph.y + glyph.h / 2 - 4;
    auto const ink = Pal().textDim;
    ComPtr<ID2D1SolidColorBrush> brush;
    painter.dc()->CreateSolidColorBrush(D2D1::ColorF(ink.r, ink.g, ink.b, ink.a), &brush);
    if (brush != nullptr) {
      float const arc = std::min(1.0f, m_searchReveal / 0.8f);
      if (arc >= 1)
        painter.dc()->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), 15, 15), brush.Get(), 2.5f);
      for (int i = 0; arc < 1 && i < 48; ++i) {
        float const begin = static_cast<float>(i) / 48;
        if (begin >= arc) break;
        float const end = std::min(arc, static_cast<float>(i + 1) / 48);
        auto const point = [&](float t) {
          return D2D1::Point2F(x + 15 * std::cos(t * 6.2831853f),
                               y + 15 * std::sin(t * 6.2831853f));
        };
        painter.dc()->DrawLine(point(begin), point(end), brush.Get(), 2.5f);
      }
      float const handle = std::clamp((m_searchReveal - 0.8f) / 0.2f, 0.0f, 1.0f);
      if (handle > 0)
        painter.dc()->DrawLine(D2D1::Point2F(x + 11, y + 11),
                               D2D1::Point2F(x + 11 + 12 * handle, y + 11 + 12 * handle),
                               brush.Get(), 2.5f);
    }
  }
  if (fade) painter.popOpacity();
}

}  // namespace cr
