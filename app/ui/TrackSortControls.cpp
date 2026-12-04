#include "ui/TrackSortControls.h"

#include "ui/Icons.h"

#include <utility>

namespace cr {
TrackSortButton::TrackSortButton(std::function<void()> click, bool direction)
    : Button(L"", std::move(click)), m_direction(direction) {
  style.size = 13.5f;
  style.weight = 500;
  tooltip = direction ? L"Click to reverse the order" : L"Sort by";
}
void TrackSortButton::paint(Painter& p) {
  if (m_direction) p.fillRound(localBounds(), m_bounds.h / 2, Pal().primaryFaint);
  Button::paint(p);
  if (m_direction) {
    p.strokeRound(localBounds(), m_bounds.h / 2, 1, Pal().primarySoft);
    return;
  }
  TextStyle glyph;
  glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                  : L"Segoe MDL2 Assets";
  glyph.size = 14;
  p.drawText(p.text().layout(icon::Sort, glyph, 20, 22).Get(), Point{.x = 12, .y = 12},
             Pal().textDim);
  glyph.size = 10;
  p.drawText(p.text().layout(icon::Down, glyph, 14, 20).Get(), Point{.x = m_bounds.w - 23, .y = 14},
             Pal().textDim);
}

void UpdateTrackSortButtons(Button& chip, Button& direction, TrackSort key, bool ascending) {
  std::wstring order;
  if (key == TrackSort::Duration)
    order = ascending ? L"Shortest first" : L"Longest first";
  else if (key == TrackSort::DateAdded || key == TrackSort::Year)
    order = ascending ? L"Oldest first" : L"Newest first";
  else
    order = ascending ? L"A to Z" : L"Z to A";
  UpdateSortButtons(chip, direction, TrackSortName(key), order, ascending);
}
void UpdateSortButtons(Button& chip, Button& direction, const std::wstring& name,
                       const std::wstring& order, bool ascending) {
  chip.setLabel(L"\u2003 " + name + L" \u2003");
  chip.a11y.name = name;
  direction.setLabel((ascending ? L"\u2191 " : L"\u2193 ") + order);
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
