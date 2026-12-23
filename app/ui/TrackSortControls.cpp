// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TrackSortControls.h"

#include "ui/Icons.h"
#include "util/I18n.h"

#include <utility>

namespace cr {
TrackSortButton::TrackSortButton(std::function<void()> click, bool direction)
    : Button(L"", std::move(click)), m_direction(direction) {
  style.size = 13.5f;
  style.weight = 500;
  tooltip = direction ? Tr(L"Click to reverse the order") : Tr(L"Sort by");
}
void TrackSortButton::setOrder(const std::wstring& text, bool ascending) {
  if (text == m_order && ascending == m_ascending) return;
  bool const initial = m_order.empty();
  m_previous = m_order;
  m_order = text;
  m_ascending = ascending;
  float const capsuleWidth =
      std::ceil(H()->text().measure(text, style).widthIncludingTrailingWhitespace) +
      (m_direction ? 52.0f : 70.0f);
  if (initial) {
    m_width.set(capsuleWidth);
    m_arrow.set(ascending ? 0.0f : 1.0f);
  } else {
    m_width.animateTo(capsuleWidth, 230);
    m_arrow.animateTo(ascending ? 0.0f : 1.0f, 230);
    m_change.set(0);
    m_change.animateTo(1, 230);
  }
  a11y.name = text;
  invalidateLayout();
}
Size TrackSortButton::measure(Size available) {
  if (m_order.empty()) return Button::measure(available);
  return Size{.w = m_width.value(), .h = 40};
}
void TrackSortButton::paint(Painter& p) {
  if (m_direction) p.fillRound(localBounds(), m_bounds.h / 2, Pal().primaryFaint);
  Button::paint(p);
  {
    if (m_direction) p.strokeRound(localBounds(), m_bounds.h / 2, 1, Pal().primarySoft);
    float const t = m_change.value();
    p.pushClip(localBounds());
    auto const draw = [&](const std::wstring& text, float opacity, float offset) {
      if (text.empty() || opacity <= 0) return;
      TextStyle label = style;
      label.align = DWRITE_TEXT_ALIGNMENT_LEADING;
      label.trim = false;
      float const textWidth = p.text().measure(text, label).widthIncludingTrailingWhitespace;
      float const groupWidth = textWidth + (m_direction ? 24.0f : 50.0f);
      float const groupLeft = (m_bounds.w - groupWidth) / 2;
      float const left = groupLeft + (m_direction ? 24.0f : 26.0f);
      // Never reflow a capsule label while its width is animating or pixel-rounded.
      // The capsule clip handles its temporary size; the text keeps one stable line.
      auto const layout = p.text().layout(text, label, std::ceil(textWidth) + 2);
      DWRITE_TEXT_METRICS metrics{};
      layout->GetMetrics(&metrics);
      p.drawText(layout.Get(), Point{.x = left, .y = (m_bounds.h - metrics.height) / 2 + offset},
                 WithAlpha(Pal().text, opacity));
    };
    draw(m_previous, 1 - t, -7 * t);
    draw(m_order, t, 7 * (1 - t));
    if (m_direction) {
      float const center = m_bounds.h / 2;
      p.save();
      float const textWidth = p.text().measure(m_order, style).widthIncludingTrailingWhitespace;
      p.translate((m_bounds.w - textWidth - 24) / 2 + 8, center);
      p.rotate(180 * m_arrow.value(), 0, 0);
      p.fillRound({.x = -0.85f, .y = -5, .w = 1.7f, .h = 11}, 0.85f, Pal().textDim);
      p.fillPolygon({{.x = -4.5f, .y = -1},
                     {.x = 0, .y = -5.5f},
                     {.x = 4.5f, .y = -1},
                     {.x = 3.3f, .y = 0.2f},
                     {.x = 0, .y = -3.1f},
                     {.x = -3.3f, .y = 0.2f}},
                    Pal().textDim);
      p.restore();
    } else {
      TextStyle glyph;
      glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                      : L"Segoe MDL2 Assets";
      glyph.size = 14;
      glyph.align = DWRITE_TEXT_ALIGNMENT_CENTER;
      auto const iconLayout = p.text().layout(icon::Sort, glyph, 18, 24);
      DWRITE_TEXT_METRICS metrics{};
      iconLayout->GetMetrics(&metrics);
      float const textWidth = p.text().measure(m_order, style).widthIncludingTrailingWhitespace;
      float const groupLeft = (m_bounds.w - textWidth - 50) / 2;
      p.drawText(iconLayout.Get(), {.x = groupLeft, .y = (m_bounds.h - metrics.height) / 2},
                 Pal().textDim);
      p.save();
      p.translate(groupLeft + 26 + textWidth + 16, m_bounds.h / 2);
      p.fillPolygon({{.x = -5, .y = -1.5f},
                     {.x = -3.8f, .y = -2.7f},
                     {.x = 0, .y = 1.1f},
                     {.x = 3.8f, .y = -2.7f},
                     {.x = 5, .y = -1.5f},
                     {.x = 0, .y = 3.5f}},
                    Pal().textDim);
      p.restore();
    }
    p.popClip();
    if (m_width.moving()) invalidateLayout();
    return;
  }
}

void UpdateTrackSortButtons(Button& chip, Button& direction, TrackSort key, bool ascending) {
  std::wstring order;
  if (key == TrackSort::Duration)
    order = ascending ? Tr(L"Shortest First") : Tr(L"Longest First");
  else if (key == TrackSort::DateAdded || key == TrackSort::Year)
    order = ascending ? Tr(L"Oldest First") : Tr(L"Newest First");
  else
    order = ascending ? Tr(L"A to Z") : Tr(L"Z to A");
  UpdateSortButtons(chip, direction, TrackSortName(key), order, ascending);
}
void UpdateSortButtons(Button& chip, Button& direction, const std::wstring& name,
                       const std::wstring& order, bool ascending) {
  if (auto* capsule = dynamic_cast<TrackSortButton*>(&chip))
    capsule->setOrder(name, true);
  else
    chip.setLabel(name);
  chip.a11y.name = name;
  if (auto* capsule = dynamic_cast<TrackSortButton*>(&direction))
    capsule->setOrder(order, ascending);
  else
    direction.setLabel(order);
  direction.a11y.name = order;
}

void ShowTrackSortMenu(const Button& anchor, TrackSort selected,
                       const std::function<void(TrackSort)>& choose) {
  std::vector<MenuItem> items;
  for (TrackSort const key : {TrackSort::Title, TrackSort::Artist, TrackSort::Album,
                              TrackSort::DateAdded, TrackSort::Duration, TrackSort::Year}) {
    MenuItem item;
    item.label = TrackSortName(key);
    item.glyph = SortGlyph(item.label.c_str());
    item.systemIcon = true;
    item.checked = key == selected;
    item.onClick = [choose, key] { choose(key); };
    items.push_back(std::move(item));
  }
  ShowMenu(items, anchor.toWindow(Point{.y = anchor.bounds().h + 4}));
}
}  // namespace cr
