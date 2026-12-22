// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/Automation.h"
#include "ui/EmptyState.h"
#include "ui/Icons.h"
#include "ui/SearchTitle.h"
#include "ui/Shell.h"
#include "ui/TrackList.h"
#include "ui/TrackSortControls.h"
#include "ui/TrackToolbar.h"
#include "util/Text.h"
#include "util/I18n.h"
#include "util/Counts.h"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <string_view>

namespace cr {
namespace {

// Keep the title separate from the actions on narrow pages; wrap actions before they can overlap.
class SearchHeader : public Widget {
 public:
  std::shared_ptr<Widget> titles;
  std::vector<std::shared_ptr<Widget>> actions;
  Size measure(Size avail) override { return Size{.w = avail.w, .h = layout(avail.w, false)}; }
  void arrange(Rect r) override {
    m_bounds = r;
    layout(r.w, true);
  }

 private:
  float layout(float availableWidth, bool place) {
    float const room = std::max(1.0f, availableWidth - 48);
    Size const ts = titles->desired(Size{.w = room, .h = 100});
    float const actionWidth =
        std::accumulate(actions.begin(), actions.end(), 0.0f, [&](float sum, const auto& action) {
          return sum + action->desired(Size{.w = room, .h = 100}).w + 6;
        });
    bool const wide = room >= actionWidth + 320;
    float const titleWidth = wide ? room - actionWidth - 12 : room;
    float x = wide ? availableWidth - 20 - actionWidth : 28;
    float y = wide ? 26 : 22 + ts.h + 12;
    float rowHeight = 0;
    if (place) titles->arrange(Rect{.x = 28, .y = 22, .w = titleWidth, .h = ts.h});
    for (auto const& action : actions) {
      Size const size = action->desired(Size{.w = room, .h = 100});
      if (x > 28 && x + size.w > availableWidth - 20) {
        x = 28;
        y += rowHeight + 6;
        rowHeight = 0;
      }
      if (place) action->arrange(Rect{.x = x, .y = y, .w = std::min(room, size.w), .h = size.h});
      x += size.w + 6;
      rowHeight = std::max(rowHeight, size.h);
    }
    return std::max(y + rowHeight, 22 + ts.h) + 8;
  }
};

// Both bodies retain their geometry. Departing tracks can finish painting while the empty
// state enters; only current search results participate in input and accessibility.
class SearchBody final : public Widget {
 public:
  SearchBody(std::shared_ptr<TrackList> list, std::shared_ptr<EmptyState> empty)
      : m_list(std::move(list)), m_empty(std::move(empty)) {
    flex = 1;
    add(m_list);
    add(m_empty);
    m_empty->a11y.exposed = false;
  }
  void showEmpty(bool empty) {
    m_list->a11y.exposed = !empty;
    m_empty->a11y.exposed = empty;
    if (empty == m_isEmpty) return;
    m_isEmpty = empty;
    m_amount.animateTo(empty ? 1.0f : 0.0f, 280);
    invalidate();
  }
  Size measure(Size avail) override { return avail; }
  Widget* hitTest(Point local) override {
    if (!visible || !localBounds().contains(local)) return nullptr;
    return m_isEmpty ? this : m_list->hitTest(local);
  }
  void paint(Painter& painter) override {
    painter.pushClip(localBounds());
    m_list->paint(painter);
    float const t = m_amount.value();
    // Let the last rows depart before the empty message takes prominence.
    float const a = std::clamp((t - 0.25f) / 0.75f, 0.0f, 1.0f);
    if (a > 0) {
      m_empty->setSearchReveal(a);
      if (a < 0.999f) painter.pushOpacity(a, m_empty->children().front()->bounds().inflated(20));
      painter.save();
      painter.translate(0, 18 * (1 - a));
      m_empty->paint(painter);
      painter.restore();
      if (a < 0.999f) painter.popOpacity();
    }
    painter.popClip();
  }

 private:
  std::shared_ptr<TrackList> m_list;
  std::shared_ptr<EmptyState> m_empty;
  AnimatedFloat m_amount{0};
  bool m_isEmpty = false;
};

class SearchPage : public Page {
 public:
  SearchPage() {
    a11y.name = Tr(L"Search");
    auto const head = std::make_shared<SearchHeader>();
    auto const titles = std::make_shared<Stack>(true);
    titles->cross = Align::Stretch;
    titles->spacing = 2;
    TextStyle title;
    title.size = 28;
    title.weight = 700;
    TextStyle subtitle;
    subtitle.size = 13.5f;
    m_title = std::make_shared<SearchTitle>(Tr(L"Search"), title);
    m_sub = std::make_shared<Label>(L"", subtitle, true);
    titles->add(m_title);
    titles->add(m_sub);
    head->titles = titles;
    head->add(titles);
    auto const play = MakeTrackPlayButton([this] {
      if (!m_idx.empty()) Ctl().playIndices(m_idx, 0);
    });
    auto const shuffle = std::make_shared<Button>(
        Tr(L"Shuffle"),
        [this] {
          if (!m_idx.empty()) Ctl().shuffleIndices(m_idx);
        },
        true);
    shuffle->setCardShuffle(true);
    shuffle->tooltip = Tr(L"Play a random song and keep shuffling");
    m_sort = std::make_shared<TrackSortButton>([this] { sortMenu(); }, false);
    m_sort->tooltip = Tr(L"Sort by");
    m_direction = std::make_shared<TrackSortButton>(
        [this] {
          m_asc = !m_asc;
          recompute(true);
        },
        true);
    m_direction->tooltip = Tr(L"Click to reverse the order");
    head->actions = {play, shuffle, m_sort, m_direction};
    for (auto const& action : head->actions)
      head->add(action);
    add(head);
    m_list = std::make_shared<TrackList>();
    m_list->a11y.name = Tr(L"Search results");
    m_list->animateFiltering = true;
    m_empty = std::make_shared<EmptyState>(icon::Search, Tr(L"No Songs Match"), L"");
    m_body = std::make_shared<SearchBody>(m_list, m_empty);
    add(m_body);
  }

  void setFilter(const std::wstring& query) override {
    auto const trimmed = vw::Trim(vw::Narrow(query));
    if (trimmed == m_query) return;
    m_query = trimmed;
    m_tokens.clear();
    std::ranges::copy_if(vw::Split(vw::Lower(m_query), ' '), std::back_inserter(m_tokens),
                         [](const auto& token) { return !token.empty(); });
    recompute();
  }
  void shown() override { tick(); }
  void tick() override {
    auto const& c = Ctl();
    if (m_seenLib != c.libSerial) recompute();
    if (m_seenUser != c.userSerial || m_seenTrack != c.trackSerial) {
      m_seenUser = c.userSerial;
      m_seenTrack = c.trackSerial;
      m_list->rebind();
    }
  }
  void arrange(Rect r) override {
    bool const album = r.w > 900;
    if (album != m_list->albumColumn) {
      m_list->albumColumn = album;
      m_list->rebind();
    }
    Page::arrange(r);
  }

 private:
  // `query` is lower-case. The track's search blob already holds its lower-cased title, artist and
  // album ("title\x1fartist\x1falbum\x1fformat"), so no string is built per result.
  static int score(const vw::Track& track, std::string_view query) {
    std::string_view const blob = track.searchBlob;
    size_t const titleEnd = blob.find('\x1f');
    std::string_view const title = blob.substr(0, titleEnd);
    if (title == query) return 5;
    if (title.starts_with(query)) return 4;
    if (title.find(query) != std::string_view::npos) return 3;
    if (titleEnd == std::string_view::npos) return 1;
    size_t const artistEnd = blob.find('\x1f', titleEnd + 1);
    size_t const albumEnd =
        artistEnd == std::string_view::npos ? artistEnd : blob.find('\x1f', artistEnd + 1);
    std::string_view const rest = blob.substr(titleEnd + 1, albumEnd - titleEnd - 1);
    return rest.find(query) != std::string_view::npos ? 2 : 1;
  }
  void sortMenu() {
    ShowTrackSortMenu(*m_sort, m_key, [this](TrackSort key) {
      m_key = key;
      recompute(true);
    });
  }
  void recompute(bool animateScroll = false) {
    auto const& c = Ctl();
    std::vector<int> found;
    if (c.snap && !m_tokens.empty()) {
      for (size_t i = 0; i < c.snap->tracks.size(); ++i) {
        auto const& track = c.snap->tracks[i];
        auto const& blob = track.searchBlob;
        if (m_query.starts_with('.')) {
          auto const extension = vw::PathToUtf8(vw::PathFromUtf8(track.path).extension());
          if (vw::EqualsNoCase(extension, m_query)) found.push_back(static_cast<int>(i));
          continue;
        }
        if (std::ranges::all_of(m_tokens, [&blob](auto const& token) {
              return blob.find(token) != std::string::npos;
            }))
          found.push_back(static_cast<int>(i));
      }
    }
    m_idx = SortedTracks(found, m_key, m_asc);
    int best = -1, bestScore = 0;
    auto const query = vw::Lower(m_query);
    for (size_t row = 0; row < m_idx.size(); ++row) {
      int const value = score(c.snap->tracks[static_cast<size_t>(m_idx[row])], query);
      if (value > bestScore) {
        bestScore = value;
        best = static_cast<int>(row);
      }
    }
    m_list->highlightRow = bestScore >= 3 ? best : -1;
    m_list->setIndices(m_idx, animateScroll);
    if (animateScroll) m_list->scrollTo(0, true);
    m_empty->setContent(
        icon::Search, Tr(L"No Songs Match"),
        Fmt(L"Nothing found for \"{}\". Try fewer or different words.", Wide(m_query)));
    m_body->showEmpty(m_idx.empty());
    m_title->setQuery(Fmt(L"Results for \"{}\"", Wide(m_query)));
    m_sub->setText(Wide(SongCount(m_idx.size())));
    UpdateTrackSortButtons(*m_sort, *m_direction, m_key, m_asc);
    m_seenLib = c.libSerial;
    invalidateLayout();
    UiaStructureChanged();
  }

  std::shared_ptr<SearchTitle> m_title;
  std::shared_ptr<Label> m_sub;
  std::shared_ptr<Button> m_sort, m_direction;
  std::shared_ptr<TrackList> m_list;
  std::shared_ptr<EmptyState> m_empty;
  std::shared_ptr<SearchBody> m_body;
  std::vector<int> m_idx;
  std::vector<std::string> m_tokens;
  std::string m_query;
  TrackSort m_key = TrackSort::Title;
  bool m_asc = true;
  uint64_t m_seenLib = 0, m_seenUser = 0, m_seenTrack = 0;
};

}  // namespace

std::shared_ptr<Page> MakeSearchPage() {
  return std::make_shared<SearchPage>();
}

}  // namespace cr
