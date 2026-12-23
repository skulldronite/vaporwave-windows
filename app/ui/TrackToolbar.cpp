// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TrackToolbar.h"

#include "util/I18n.h"

#include <algorithm>
#include <deque>
#include <unordered_map>
#include <utility>

namespace cr {
namespace {
class OutlinePlay : public Button {
 public:
  explicit OutlinePlay(std::function<void()> action) : Button(L"", std::move(action), true) {
    width = height = 36;
    a11y.name = Tr(L"Play all");
    tooltip = Tr(L"Play all");
  }
  void paint(Painter& p) override {
    Button::paint(p);
    Point const c{.x = m_bounds.w / 2, .y = m_bounds.h / 2};
    Color const ink = WithAlpha(Pal().onPrimary, a11y.enabled ? 1.0f : 0.4f);
    p.fillPolygon({{.x = c.x - 4.5f, .y = c.y - 7.5f},
                   {.x = c.x + 7.5f, .y = c.y},
                   {.x = c.x - 4.5f, .y = c.y + 7.5f}},
                  ink);
    p.fillPolygon({{.x = c.x - 2.5f, .y = c.y - 4.0f},
                   {.x = c.x + 4.5f, .y = c.y},
                   {.x = c.x - 2.5f, .y = c.y + 4.0f}},
                  Pal().primary);
  }
};
}  // namespace
std::shared_ptr<Button> MakeTrackPlayButton(std::function<void()> action) {
  return std::make_shared<OutlinePlay>(std::move(action));
}

TrackToolbar::TrackToolbar(std::wstring naturalName, bool naturalAscending,
                           std::function<void()> changed, const std::function<void(bool)>& play)
    : Stack(false),
      m_naturalName(std::move(naturalName)),
      m_naturalAscending(naturalAscending),
      m_ascending(naturalAscending),
      m_changed(std::move(changed)) {
  height = 60;
  padding = Insets(20, 8);
  spacing = 8;
  cross = Align::Center;
  a11y.role = Role::Pane;
  a11y.name = Tr(L"Track controls");
  m_sortButton = std::make_shared<TrackSortButton>([this] { menu(); }, false);
  m_direction = std::make_shared<TrackSortButton>(
      [this] {
        m_ascending = !m_ascending;
        refresh();
        m_changed();
      },
      true);
  add(m_sortButton);
  add(m_direction);
  add(std::make_shared<Spacer>(0.0f, 0.0f, 1.0f));
  m_shuffle = std::make_shared<Button>(L"", [play] { play(true); });
  m_shuffle->width = m_shuffle->height = 44;
  m_shuffle->setCardShuffle(true);
  m_shuffle->a11y.name = Tr(L"Shuffle");
  m_shuffle->tooltip = Tr(L"Play a random song and keep shuffling");
  m_play = MakeTrackPlayButton([play] { play(false); });
  add(m_shuffle);
  add(m_play);
  refresh();
}
void TrackToolbar::chooseSort(std::optional<TrackSort> key, bool ascending) {
  m_sort = key;
  m_ascending = ascending;
  refresh();
  m_changed();
}
void TrackToolbar::refresh() {
  if (m_sort) {
    UpdateTrackSortButtons(*m_sortButton, *m_direction, *m_sort, m_ascending);
  } else {
    std::wstring order = m_ascending ? Tr(L"A to Z") : Tr(L"Z to A");
    if (m_naturalName == Tr(L"Recently Added") || m_naturalName == Tr(L"Recently Played"))
      order = m_ascending ? Tr(L"Oldest First") : Tr(L"Newest First");
    else if (m_naturalName == Tr(L"Most Played"))
      order = m_ascending ? Tr(L"Lowest First") : Tr(L"Highest First");
    else if ((m_naturalName == Tr(L"Album Order") || m_naturalName == Tr(L"Playlist Order")))
      order = m_ascending ? Tr(L"Track Order") : Tr(L"Reverse Order");
    UpdateSortButtons(*m_sortButton, *m_direction, m_naturalName, order, m_ascending);
  }
}
std::vector<int> TrackToolbar::ordered(const std::vector<int>& tracks) const {
  if (m_sort) return SortedTracks(tracks, *m_sort, m_ascending);
  auto ordered = tracks;
  if (m_ascending != m_naturalAscending) std::ranges::reverse(ordered);
  return ordered;
}
void TrackToolbar::orderPlaylist(std::vector<int>& tracks, std::vector<size_t>& positions) const {
  if (!m_sort) {
    if (m_ascending != m_naturalAscending) {
      std::ranges::reverse(tracks);
      std::ranges::reverse(positions);
    }
    return;
  }
  std::unordered_map<int, std::deque<size_t>> source;
  for (size_t i = 0; i < tracks.size(); ++i)
    source[tracks[i]].push_back(positions[i]);
  tracks = ordered(tracks);
  for (size_t i = 0; i < tracks.size(); ++i) {
    auto& occurrences = source.at(tracks[i]);
    positions[i] = occurrences.front();
    occurrences.pop_front();
  }
}
void TrackToolbar::setAvailable(bool available) {
  m_play->setEnabled(available);
  m_shuffle->setEnabled(available);
}
void TrackToolbar::paint(Painter& painter) {
  painter.fillRect(localBounds(), Pal().container);
  Stack::paint(painter);
  painter.fillRect(Rect{.x = padding.l,
                        .y = m_bounds.h - 1,
                        .w = std::max(0.0f, m_bounds.w - padding.l - padding.r),
                        .h = 1},
                   WithAlpha(Pal().outlineVar, 0.55f));
}
void TrackToolbar::menu() {
  std::vector<MenuItem> items;
  MenuItem natural;
  natural.label = Fmt(L"Default ({})", m_naturalName);
  natural.glyph = SortGlyph(m_naturalName.c_str());
  natural.systemIcon = true;
  natural.checked = !m_sort;
  natural.onClick = [this] { chooseSort(std::nullopt, m_naturalAscending); };
  items.push_back(std::move(natural));
  for (auto const key : {TrackSort::Title, TrackSort::Artist, TrackSort::Album,
                         TrackSort::DateAdded, TrackSort::Duration, TrackSort::Year}) {
    MenuItem item;
    item.label = TrackSortName(key);
    item.glyph = SortGlyph(item.label.c_str());
    item.systemIcon = true;
    item.checked = m_sort == key;
    item.onClick = [this, key] { chooseSort(key, true); };
    items.push_back(std::move(item));
  }
  ShowMenu(items, m_sortButton->toWindow(Point{.y = m_sortButton->bounds().h + 4}));
}
}  // namespace cr
