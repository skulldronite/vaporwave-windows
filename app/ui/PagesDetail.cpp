// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include <numeric>
// The detail pages: one album, artist, genre or playlist, with its songs.
#include "core/App.h"
#include "ui/ArtDialogs.h"
#include "ui/ArtistAlbums.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/DetailHeader.h"
#include "ui/EmptyState.h"
#include "ui/Icons.h"
#include "ui/PlaylistActions.h"
#include "ui/Shell.h"
#include "ui/Spotlights.h"
#include "ui/TrackList.h"
#include "ui/TrackSections.h"
#include "ui/TrackToolbar.h"
#include "util/Counts.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <utility>

namespace cr {

namespace {

class DetailPage : public Page {
 public:
  DetailPage(const Detail& d, std::function<void()> back) : m_d(d) {
    auto const head = MakeDetailHeader();
    auto const backBtn = std::make_shared<IconButton>(L"\xE72B", 18.0f, 40.0f, std::move(back),
                                                      false, L"Segoe Fluent Icons");
    backBtn->a11y.name = Tr(L"Back");
    backBtn->tooltip = Tr(L"Back");
    head->add(backBtn);
    m_cover = std::make_shared<ImageView>(d.kind == Detail::Artist ? 105.0f : 20.0f);
    m_cover->circle = d.kind == Detail::Artist;
    m_cover->width = 210;
    m_cover->height = 210;
    m_cover->margin = Insets(8, 0, 12, 0);
    head->add(d.kind == Detail::Playlist ? MakePlaylistCover(m_cover, d.id) : m_cover);
    auto const col = std::make_shared<Stack>(true);
    col->flex = 1;
    col->spacing = 4;
    col->centerMain = true;
    TextStyle k;
    k.size = 12;
    k.tracking = 1.68f;
    k.weight = 700;
    k.trim = false;
    TextStyle t;
    t.size = 38;
    t.trim = false;
    t.maxLines = 2;
    t.weight = 750;
    TextStyle s;
    s.size = 14;
    s.trim = false;
    static const wchar_t* kinds[] = {TrNoop(L"ALBUM"), TrNoop(L"ARTIST"), TrNoop(L"GENRE"),
                                     TrNoop(L"PLAYLIST")};
    auto const kind = std::make_shared<Label>(TrP(kinds[static_cast<size_t>(d.kind)]), k);
    kind->accent = true;
    col->add(kind);
    m_title = std::make_shared<Label>(L"", t);
    m_meta = std::make_shared<Label>(L"", s, true);
    col->add(m_title);
    if (d.kind == Detail::Album) {
      m_artist = MakeArtistLink();
      m_artist->height = 28;
      m_artist->style.size = 13;
      col->add(m_artist);
    }
    col->add(m_meta);
    head->add(col);
    auto const buttons = MakeDetailActions();
    auto const playTracks = [this](bool random) {
      auto const& tracks = m_list->indices();
      if (tracks.empty()) {
        if (m_d.kind == Detail::Playlist) H()->showToast(Tr(L"This Playlist Is Empty"));
        return;
      }
      if (random)
        Ctl().shuffleIndices(tracks);
      else
        Ctl().playIndices(tracks, 0);
    };
    auto natural = d.kind == Detail::Genre ? Tr(L"Title") : Tr(L"Album Order");
    if (d.kind == Detail::Playlist) natural = Tr(L"Playlist Order");
    m_toolbar = std::make_shared<TrackToolbar>(
        natural, true,
        [this] {
          build(true);
          m_list->scrollTo(0, true);
        },
        playTracks);
    if (d.kind == Detail::Playlist) {
      uint64_t const pid = d.id;
      AddPlaylistActions(*buttons, pid, backBtn->onClick);
    }
    head->add(buttons);
    m_head = head;
    if (d.kind == Detail::Artist) m_artistAlbums = std::make_shared<ArtistAlbums>();
    m_list = std::make_shared<TrackList>(d.kind == Detail::Album);
    m_list->hideGoTo = d.kind == Detail::Album;
    if (d.kind == Detail::Playlist) m_list->playlistId = d.id;
    m_empty = std::make_shared<EmptyState>(icon::Music, L"", L"");
    m_empty->flex = 0;
    m_empty->height = 220;
    std::shared_ptr<Widget> leading = m_empty;
    if (m_artistAlbums) leading = MakeTrackSections(m_artistAlbums, m_empty);
    m_list->setSections(head, m_toolbar, leading);
    add(m_list);
    build();
    m_seenLib = Ctl().libSerial;
    m_seenUser = Ctl().userSerial;
    m_seenTrack = Ctl().trackSerial;
  }

  void shown() override { tick(); }

  void tick() override {
    auto const& c = Ctl();
    if (m_seenLib != c.libSerial || (m_d.kind == Detail::Playlist && m_seenUser != c.userSerial)) {
      m_seenLib = c.libSerial;
      m_seenUser = c.userSerial;
      build(true);
      return;
    }
    if (m_seenTrack != c.trackSerial || m_seenUser != c.userSerial) {
      m_seenTrack = c.trackSerial;
      m_seenUser = c.userSerial;
      m_list->rebind();
    }
  }

 private:
  void build(bool keepScroll = false) {
    auto const snap = Ctl().snap;
    if (!snap) return;

    m_artKey.reset();  // Cancel callbacks belonging to the previous detail content.
    std::vector<int> idx;
    std::vector<size_t> playlistPositions;
    std::string title, meta;
    int cover = -1;
    std::string customArt;
    bool found = false;
    if (m_artist) {
      SetPageSectionVisible(*m_artist, false);
      m_artist->onClick = {};
      m_artist->setLabel(L"");
    }
    switch (m_d.kind) {
      case Detail::Spotlight:
        break;
      case Detail::Album:
        if (auto const foundAlbum = std::ranges::find_if(
                snap->albums,
                [&](const auto& album) {
                  return !album.tracks.empty() &&
                         snap->tracks[static_cast<size_t>(album.tracks.front())].albumKey ==
                             m_d.key;
                });
            foundAlbum != snap->albums.end()) {
          auto const& a = *foundAlbum;
          found = true;
          idx = OrderedAlbumTracks(a);
          title = a.name;
          meta = a.year != 0 ? std::to_string(a.year) : "";
          if (!a.artist.empty()) {
            auto const artist = snap->tracks[static_cast<size_t>(a.tracks[0])].primaryArtist;
            SetArtistLinkText(*m_artist, Wide(a.artist));
            m_artist->a11y.name = Fmt(L"Go to artist: {}", Wide(a.artist));
            m_artist->tooltip = Wide(a.artist);
            m_artist->maxWidth = -1;
            m_artist->maxWidth = m_artist->desired(Size{.w = 10000, .h = 28}).w;
            m_artist->onClick = [detail = Detail{.kind = Detail::Artist, .key = artist}] {
              OpenDetail(detail);
            };
            SetPageSectionVisible(*m_artist, true);
          }
          cover = a.coverTrack;
          break;
        }
        break;
      case Detail::Artist:
        if (auto const foundArtist =
                std::ranges::find(snap->artists, m_d.key, &vw::ArtistInfo::name);
            foundArtist != snap->artists.end()) {
          auto const& a = *foundArtist;
          found = true;
          idx = SortedTracks(a.tracks, TrackSort::Album, true);
          title = a.name;
          meta = AlbumCount(static_cast<size_t>(a.albumCount));
          cover = a.coverTrack;
          break;
        }
        break;
      case Detail::Genre:
        if (auto const foundGenre = std::ranges::find(snap->genres, m_d.key, &vw::GenreInfo::name);
            foundGenre != snap->genres.end()) {
          auto const& g = *foundGenre;
          found = true;
          idx = SortedTracks(g.tracks, TrackSort::Title, true);
          title = g.name;
          cover = g.coverTrack;
          break;
        }
        break;
      case Detail::Playlist:
        if (auto const* pl = Ctl().user.findPlaylist(m_d.id)) {
          found = true;
          title = pl->name;
          customArt = pl->customArt;
          for (size_t position = 0; position < pl->tracks.size(); ++position) {
            int const i = snap->indexOf(pl->tracks[position]);
            if (i >= 0) {
              idx.push_back(i);
              playlistPositions.push_back(position);
            }
          }
          int const ci = (pl->coverTrack != 0u) ? snap->indexOf(pl->coverTrack) : -1;
          cover = idx.empty() ? -1 : idx.front();
          if (ci >= 0) cover = ci;
        }
        break;
    }
    if (m_toolbar) {
      if (m_d.kind == Detail::Playlist)
        m_toolbar->orderPlaylist(idx, playlistPositions);
      else
        idx = m_toolbar->ordered(idx);
      m_toolbar->setAvailable(!idx.empty());
      m_list->groupDiscs = m_toolbar->naturalOrder();
    }
    SetPageSectionVisible(*m_head, found);
    if (m_artistAlbums) m_artistAlbums->setArtist(found ? m_d.key : std::string{}, idx.size());
    SetPageSectionVisible(*m_toolbar, found);
    SetPageSectionVisible(*m_empty, !found || idx.empty());
    if (!found) {
      static const wchar_t* glyphs[] = {icon::Album, icon::Artist, icon::Genre, icon::Playlist};
      static const wchar_t* missing[] = {TrNoop(L"Album Not Found"), TrNoop(L"Artist Not Found"),
                                         TrNoop(L"Genre Not Found"), TrNoop(L"Playlist Not Found")};
      auto const kind = static_cast<size_t>(m_d.kind);
      m_empty->setContent(glyphs[kind], TrP(missing[kind]),
                          m_d.kind == Detail::Playlist
                              ? Tr(L"It may have been deleted.")
                              : Tr(L"It may have been removed from the library."));
      m_title->setText(L"");
      m_meta->setText(L"");
      a11y.name = TrP(missing[kind]);
      m_list->a11y.name.clear();
      m_list->setIndices({});
      m_cover->setBitmap(nullptr);
      m_cover->noArt = true;
      return;
    }
    m_empty->setContent(icon::Music, Tr(L"This Playlist Is Empty"),
                        Tr(L"Use \"Add to playlist\" on any song to fill it."));
    double const total = std::accumulate(idx.begin(), idx.end(), 0.0, [&](double sum, int index) {
      return sum + snap->tracks[static_cast<size_t>(index)].durationSec;
    });
    std::string line = SongCount(idx.size());
    if (!idx.empty()) line += "  -  " + vw::FormatTotalDuration(total);
    if (!meta.empty()) line = meta + "  -  " + line;
    m_title->setText(Wide(title));
    m_meta->setText(Wide(line));
    a11y.name = Wide(title);
    m_list->a11y.name = m_d.kind == Detail::Artist ? Fmt(L"{} albums and songs", Wide(title))
                                                   : Fmt(L"{} songs", Wide(title));
    m_list->setIndices(idx, keepScroll, std::move(playlistPositions));
    // the big picture
    ItemData d;
    auto const use = static_cast<CoverUse>(static_cast<unsigned>(m_d.kind) + 1);
    if (!customArt.empty()) {
      FillFileCover(d, customArt, 320, use);
    } else if (cover >= 0 && std::cmp_less(cover, snap->tracks.size()))
      FillCover(d, snap->tracks[static_cast<size_t>(cover)], 320, use);
    m_cover->noArt = d.imageKey.empty();
    m_cover->setBitmap(nullptr);
    if (!d.imageKey.empty()) {
      std::weak_ptr<ImageView> const wk = m_cover;
      std::string const key = d.imageKey;
      if (auto const b = H()->images().peek(key))
        m_cover->setBitmap(b);
      else {
        m_artKey = std::make_shared<const std::string>(key);
        std::weak_ptr<const std::string> const request = m_artKey;
        H()->images().request(key, d.imageLoader, [wk, request]() {
          if (auto const currentKey = request.lock())
            if (auto const v = wk.lock()) v->setBitmap(H()->images().peek(*currentKey));
        });
      }
    }
    invalidateLayout();
  }

  Detail m_d;
  std::shared_ptr<const std::string> m_artKey;
  std::shared_ptr<Widget> m_head;
  std::shared_ptr<EmptyState> m_empty;
  std::shared_ptr<ImageView> m_cover;
  std::shared_ptr<Label> m_title, m_meta;
  std::shared_ptr<Button> m_artist;
  std::shared_ptr<TrackToolbar> m_toolbar;
  std::shared_ptr<ArtistAlbums> m_artistAlbums;
  std::shared_ptr<TrackList> m_list;
  uint64_t m_seenLib = 0, m_seenUser = 0, m_seenTrack = 0;
};

}  // namespace

std::shared_ptr<Page> MakeDetailPage(const Detail& d, std::function<void()> back) {
  if (d.kind == Detail::Spotlight) {
    auto const kind = d.id < 3 ? static_cast<SpotlightKind>(d.id) : SpotlightKind::RecentlyAdded;
    return MakeSpotlightPage(kind, std::move(back));
  }
  return std::make_shared<DetailPage>(d, std::move(back));
}

}  // namespace cr
