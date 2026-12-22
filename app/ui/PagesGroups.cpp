// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Albums, Artists, Genres and Playlists: a grid of cards; a click opens the detail page.
#include "core/App.h"
#include "ui/ArtDialogs.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/EmptyState.h"
#include "ui/GroupActions.h"
#include "ui/GroupsModel.h"
#include "ui/Icons.h"
#include "ui/PlaylistActions.h"
#include "ui/Scroll.h"
#include "ui/Shell.h"
#include "ui/Spotlights.h"
#include "ui/TrackSections.h"
#include "ui/TrackSortControls.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <algorithm>
#include <utility>

namespace cr {
using namespace groups_detail;

namespace {}  // namespace

namespace {

class GroupsPage : public Page {
 public:
  explicit GroupsPage(Kind kind) : m_kind(kind) {
    static const wchar_t* names[] = {TrNoop(L"Albums"), TrNoop(L"Artists"), TrNoop(L"Genres"),
                                         TrNoop(L"Playlists")};
    a11y.name = TrP(names[static_cast<int>(kind)]);
    auto const head = std::make_shared<Stack>(false);
    head->padding = Insets(28, 22, 20, 8);
    head->cross = Align::Center;
    auto const titles = std::make_shared<Stack>(true);
    titles->flex = 1;
    titles->spacing = 2;
    TextStyle t;
    t.size = 28;
    t.weight = 700;
    t.trim = false;
    TextStyle s;
    s.size = 13.5f;
    s.trim = false;
    m_title = std::make_shared<Label>(names[static_cast<int>(kind)], t);
    m_sub = std::make_shared<Label>(L"", s, true);
    m_sub->width = 420;
    titles->add(m_title);
    titles->add(m_sub);
    head->add(titles);
    auto const controls = std::make_shared<Stack>(false);
    controls->spacing = 8;
    controls->cross = Align::Center;
    if (kind == Kind::Playlists) {
      auto const add = std::make_shared<Button>(Tr(L"New Playlist"), [] { newPlaylist(); }, true);
      add->tooltip = Tr(L"Create an empty playlist");
      controls->add(add);
    } else {
      auto const shuffle = std::make_shared<Button>(
          Tr(L"Shuffle"),
          [] {
            auto const all = AllTrackIndices();
            if (!all.empty()) Ctl().shuffleIndices(all);
          },
          true);
      shuffle->setCardShuffle(true);
      shuffle->tooltip = Tr(L"Play your whole library in a random order");
      controls->add(shuffle);
    }
    m_sortBtn = std::make_shared<TrackSortButton>(nullptr, false);
    m_sortBtn->tooltip = Tr(L"Sort by");
    Button const* sb = m_sortBtn.get();
    m_sortBtn->onClick = [this, sb] {
      std::vector<MenuItem> items;
      for (int k = 0; std::cmp_less(k, sortNames().size()); ++k) {
        MenuItem it;
        it.label = TrP(sortNames()[static_cast<size_t>(k)]);
        it.glyph = SortGlyph(it.label.c_str());
        if (it.label == Tr(L"Most Tracks")) it.glyph = icon::Up;
        if (it.label == Tr(L"Least Tracks")) it.glyph = icon::Down;
        if (it.label == Tr(L"Albums")) it.glyph = icon::Album;
        it.systemIcon = true;
        it.checked = k == m_sort;
        it.onClick = [this, k] {
          m_sort = k;
          recompute();
        };
        items.push_back(it);
      }
      ShowMenu(items, sb->toWindow(Point{.x = 0, .y = sb->bounds().h + 4}));
    };
    m_dirBtn = std::make_shared<TrackSortButton>(
        [this] {
          m_asc = !m_asc;
          recompute();
        },
        true);
    controls->add(m_sortBtn);
    controls->add(m_dirBtn);
    head->add(controls);
    add(head);

    m_items = std::make_shared<VirtualItems>();
    m_items->grid = true;
    m_items->cellWidth = 190;
    m_items->gapX = 4;
    m_items->gapY = 4;
    m_items->padding = Insets(18, 4, 6, 24);
    m_items->cellHeight = [](float w) { return w - 20 + 70; };
    bool const circle = kind == Kind::Artists;
    m_items->create = [circle] { return std::make_shared<CoverCard>(circle); };
    m_items->bind = [this](Widget& w, int i) { bindCard(dynamic_cast<CoverCard&>(w), i); };
    m_scroll = std::make_shared<ScrollView>();
    m_scroll->flex = 1;
    m_scroll->a11y.role = Role::List;
    m_scroll->a11y.name = names[static_cast<int>(kind)];
    m_scroll->bubbleText = [this](float offset) -> std::wstring {
      if (m_groups.empty()) return L"";
      float const leadingHeight = m_leading ? m_leading->bounds().h : 0.0f;
      offset -= leadingHeight;
      if (offset < 0) return L"";
      float const rowH = m_items->itemHeight + m_items->gapY;
      int const row = std::max(0, static_cast<int>((offset - 4) / std::max(1.0f, rowH)));
      int const idx =
          std::clamp(row * std::max(1, m_cols()), 0, static_cast<int>(m_groups.size()) - 1);
      Group const& group = m_groups[static_cast<size_t>(idx)];
      if (m_kind == Kind::Albums && m_sort == 1)
        return std::wstring(1, JumpLetter(group.artistLower));
      return m_sort == 0 ? std::wstring(1, JumpLetter(group.title)) : L"";
    };
    add(m_scroll);
    static const wchar_t* glyphs[] = {icon::Album, icon::Artist, icon::Genre, icon::Playlist};
    bool const playlists = kind == Kind::Playlists;
    m_empty = std::make_shared<EmptyState>(
        glyphs[static_cast<size_t>(kind)],
        playlists ? Tr(L"No Playlists Yet") : Tr(L"Nothing Here Yet"),
        playlists ? Tr(L"Create one here, or use \"Add to playlist\" on any song.")
                  : Tr(L"Add your music folder in Settings and your library will fill in."));
    if (playlists) {
      m_leading = std::make_shared<Stack>(true);
      m_leading->cross = Align::Stretch;
      m_leading->padding = Insets(24, 8, 24, 0);
      m_leading->spacing = 16;
      m_spotlights = MakeSpotlightTiles();
      m_leading->add(m_spotlights);
      TextStyle heading;
      heading.size = 18;
      heading.weight = 650;
      m_leading->add(std::make_shared<Label>(Tr(L"Your Playlists"), heading));
      m_empty->height = 200;
      m_empty->flex = 0;
      m_leading->add(m_empty);
      m_scroll->setContent(MakeTrackSections(m_leading, m_items));
    } else {
      add(m_empty);
      m_scroll->setContent(m_items);
    }
    recompute();
    m_seenLib = Ctl().libSerial;
    m_seenUser = Ctl().userSerial;
  }

  void setFilter(const std::wstring& q) override {
    std::string const n = vw::Lower(vw::Narrow(q));
    if (n == m_filter) return;
    m_filter = n;
    recompute();
  }
  void shown() override { tick(); }

  void tick() override {
    auto const& c = Ctl();
    if (m_seenLib != c.libSerial || (m_kind == Kind::Playlists && m_seenUser != c.userSerial)) {
      m_seenLib = c.libSerial;
      m_seenUser = c.userSerial;
      recompute(true);
    }
  }

 private:
  int m_cols() const {
    return std::max(
        1, static_cast<int>(std::floor((m_scroll->bounds().w - 12 - 24 + 4) / (190.0f + 4))));
  }
  const std::vector<const wchar_t*>& sortNames() const {
    static const std::vector<const wchar_t*> albums = {
        TrNoop(L"Name"),       TrNoop(L"Artist"),      TrNoop(L"Year"),
        TrNoop(L"Date Added"), TrNoop(L"Most Tracks"), TrNoop(L"Least Tracks")};
    static const std::vector<const wchar_t*> artists = {TrNoop(L"Name"), TrNoop(L"Songs"),
                                                        TrNoop(L"Date Added"), TrNoop(L"Albums")};
    static const std::vector<const wchar_t*> genres = {TrNoop(L"Name"), TrNoop(L"Songs")};
    static const std::vector<const wchar_t*> lists = {TrNoop(L"Name"), TrNoop(L"Songs")};
    switch (m_kind) {
      case Kind::Albums:
        return albums;
      case Kind::Artists:
        return artists;
      case Kind::Genres:
        return genres;
      default:
        return lists;
    }
  }

  void recompute(bool keepScroll = false) {
    m_groups = BuildGroups(m_kind, m_filter, TrP(sortNames()[static_cast<size_t>(m_sort)]), m_asc);
    float const off = m_scroll->offset();
    m_items->setCount(static_cast<int>(m_groups.size()));
    m_scroll->scrollTo(keepScroll ? off : 0, false);
    std::wstring const sort = TrP(sortNames()[static_cast<size_t>(m_sort)]);
    bool const fixed = m_kind == Kind::Albums && m_sort >= 4;
    SetPageSectionVisible(*m_dirBtn, !fixed);
    bool const count = sort == Tr(L"Songs") || sort == Tr(L"Albums");
    bool const mostFirst = sort == Tr(L"Albums") ? m_asc : !m_asc;
    std::wstring order = m_asc ? Tr(L"A to Z") : Tr(L"Z to A");
    if (count)
      order = mostFirst ? Tr(L"Most First") : Tr(L"Least First");
    else if (sort == Tr(L"Year") || sort == Tr(L"Date Added"))
      order = m_asc ? Tr(L"Oldest First") : Tr(L"Newest First");
    UpdateSortButtons(*m_sortBtn, *m_dirBtn, sort, order, m_asc);
    static const char* unit[] = {"album", "artist", "genre", "playlist"};
    std::string s = std::to_string(m_groups.size()) + " " + unit[static_cast<int>(m_kind)] +
                    (m_groups.size() == 1 ? "" : "s");
    if (m_kind == Kind::Playlists && m_groups.empty() && m_filter.empty())
      s = Tr("No playlists yet");
    m_sub->setTextNoLayout(Wide(s));
    if (m_spotlights) RefreshSpotlightTiles(*m_spotlights);
    SetPageSectionVisible(*m_scroll, m_kind == Kind::Playlists || !m_groups.empty());
    SetPageSectionVisible(*m_empty, m_groups.empty());
    invalidateLayout();
  }

  void bindCard(CoverCard& card, int i) {
    if (i < 0 || std::cmp_greater_equal(i, m_groups.size()) || !Ctl().snap) return;
    const Group& g = m_groups[static_cast<size_t>(i)];
    ItemData d;
    d.title = Wide(g.title);
    d.subtitle = Wide(g.subtitle);
    auto const use = static_cast<CoverUse>(static_cast<unsigned>(m_kind) + 1);
    if (!g.customArt.empty()) {
      FillFileCover(d, g.customArt, 256, use);
    } else if (g.coverTrack >= 0 && std::cmp_less(g.coverTrack, Ctl().snap->tracks.size())) {
      FillCover(d, Ctl().snap->tracks[static_cast<size_t>(g.coverTrack)], 256, use);
    }
    card.setData(d);
    Detail const det = g.detail;
    card.onClick = [detail = det] { OpenDetail(detail); };
    card.setPlayAction(m_kind == Kind::Playlists
                           ? [id = det.id] { PlayPlaylist(id); }
                           : std::function<void()>{[detail = det] { PlayGroup(detail); }});
    if (m_kind == Kind::Playlists) {
      uint64_t const id = det.id;
      card.onContext = [id](Point at) { ShowPlaylistCardMenu(id, at); };
    } else
      card.onContext = [detail = det](Point at) { ShowGroupMenu(detail, at); };
  }

  static void newPlaylist() {
    ShowTextDialog(Tr(L"New Playlist"), Tr(L"Playlist Name"), L"", Tr(L"Create"),
                   [](const std::wstring& name) {
                     std::string const n = vw::Narrow(name);
                     if (Ctl().user.playlistNameTaken(n)) {
                       H()->showToast(Tr(L"A playlist with that name already exists"));
                       return;
                     }
                     Ctl().user.createPlaylist(n);
                     Ctl().notifyUserChanged();
                   });
  }

  Kind m_kind;
  std::shared_ptr<Stack> m_leading;
  std::shared_ptr<Widget> m_spotlights;
  std::shared_ptr<EmptyState> m_empty;
  std::shared_ptr<Label> m_title, m_sub;
  std::shared_ptr<Button> m_sortBtn, m_dirBtn;
  std::shared_ptr<VirtualItems> m_items;
  std::shared_ptr<ScrollView> m_scroll;
  std::vector<Group> m_groups;
  int m_sort = 0;
  bool m_asc = true;
  std::string m_filter;
  uint64_t m_seenLib = 0, m_seenUser = 0;
};

}  // namespace

std::shared_ptr<Page> MakeGroupsPage(int kind) {
  return std::make_shared<GroupsPage>(static_cast<Kind>(kind));
}

}  // namespace cr
