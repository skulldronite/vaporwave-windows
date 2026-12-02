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
#include "ui/TrackSortControls.h"
#include "util/Text.h"

#include <algorithm>
#include <utility>

namespace cr {

namespace {

class DetailPage : public Page {
public:
    DetailPage(const Detail& d, std::function<void()> back) : m_d(d) {
        auto const head = MakeDetailHeader();
        auto const backBtn =
            std::make_shared<IconButton>(L"\xE72B", 18.0f, 40.0f, std::move(back), false, L"Segoe Fluent Icons");
        backBtn->a11y.name = L"Back";
        backBtn->tooltip = L"Back";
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
        static const wchar_t* kinds[] = {L"ALBUM", L"ARTIST", L"GENRE", L"PLAYLIST"};
        auto const kind = std::make_shared<Label>(kinds[static_cast<size_t>(d.kind)], k);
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
        auto const play = std::make_shared<Button>(
            L"Play",
            [this] {
                if (m_list->indices().empty()) {
                    if (m_d.kind == Detail::Playlist) H()->showToast(L"This playlist is empty");
                    return;
                }
                Ctl().playIndices(m_list->indices(), 0);
            },
            true);
        play->a11y.name = L"Play all";
        auto const shuffle = std::make_shared<Button>(
            L"Shuffle",
            [this] {
                if (m_list->indices().empty()) {
                    if (m_d.kind == Detail::Playlist) H()->showToast(L"This playlist is empty");
                    return;
                }
                Ctl().shuffleIndices(m_list->indices());
            },
            false);
        buttons->add(play);
        shuffle->setDice(true);
        shuffle->tooltip = L"Play a random song and keep shuffling";
        buttons->add(shuffle);
        if (d.kind == Detail::Genre) {
            m_sort = std::make_shared<TrackSortButton>(
                [this] {
                    ShowTrackSortMenu(*m_sort, m_sortKey, [this](TrackSort key) {
                        m_sortKey = key;
                        build();
                    });
                },
                false);
            m_direction = std::make_shared<TrackSortButton>(
                [this] {
                    m_sortAscending = !m_sortAscending;
                    build();
                },
                true);
            UpdateTrackSortButtons(*m_sort, *m_direction, m_sortKey, m_sortAscending);
            buttons->add(m_sort);
            buttons->add(m_direction);
        }
        if (d.kind == Detail::Playlist) {
            uint64_t const pid = d.id;
            auto const art = std::make_shared<Button>(L"Artwork", [pid] { ShowPlaylistArtwork(pid); }, false);
            art->tooltip = L"Change the playlist's picture";
            buttons->add(art);
            AddPlaylistActions(*buttons, pid, backBtn->onClick);
        }
        head->add(buttons);
        m_head = head;
        add(head);

        if (d.kind == Detail::Artist) m_artistAlbums = std::make_shared<ArtistAlbums>();
        m_list = std::make_shared<TrackList>(d.kind == Detail::Album, m_artistAlbums);
        m_list->hideGoTo = d.kind == Detail::Album;
        if (d.kind == Detail::Playlist) m_list->playlistId = d.id;
        add(m_list);
        m_empty = std::make_shared<EmptyState>(icon::Music, L"", L"");
        add(m_empty);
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
        if (m_sort) UpdateTrackSortButtons(*m_sort, *m_direction, m_sortKey, m_sortAscending);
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
            for (const auto& a : snap->albums)
                if (!a.tracks.empty() && snap->tracks[static_cast<size_t>(a.tracks[0])].albumKey == m_d.key) {
                    found = true;
                    idx = OrderedAlbumTracks(a);
                    title = a.name;
                    meta = a.year != 0 ? std::to_string(a.year) : "";
                    if (!a.artist.empty()) {
                        auto const artist = snap->tracks[static_cast<size_t>(a.tracks[0])].primaryArtist;
                        SetArtistLinkText(*m_artist, Wide(a.artist));
                        m_artist->a11y.name = L"Go to artist: " + Wide(a.artist);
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
            for (const auto& a : snap->artists)
                if (a.name == m_d.key) {
                    found = true;
                    idx = SortedTracks(a.tracks, TrackSort::Album, true);
                    title = a.name;
                    meta = std::to_string(a.albumCount) + (a.albumCount == 1 ? " album" : " albums");
                    cover = a.coverTrack;
                    break;
                }
            break;
        case Detail::Genre:
            for (const auto& g : snap->genres)
                if (g.name == m_d.key) {
                    found = true;
                    idx = SortedTracks(g.tracks, m_sortKey, m_sortAscending);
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
        SetPageSectionVisible(*m_head, found);
        if (m_artistAlbums) m_artistAlbums->setArtist(found ? m_d.key : std::string{}, idx.size());
        SetPageSectionVisible(*m_list, found && !idx.empty());
        SetPageSectionVisible(*m_empty, !found || idx.empty());
        if (!found) {
            static const wchar_t* glyphs[] = {icon::Album, icon::Artist, icon::Genre, icon::Playlist};
            static const wchar_t* missing[] = {L"Album not found", L"Artist not found", L"Genre not found",
                                               L"Playlist not found"};
            auto const kind = static_cast<size_t>(m_d.kind);
            m_empty->setContent(glyphs[kind], missing[kind],
                                m_d.kind == Detail::Playlist ? L"It may have been deleted."
                                                             : L"It may have been removed from the library.");
            m_title->setText(L"");
            m_meta->setText(L"");
            a11y.name = missing[kind];
            m_list->a11y.name.clear();
            m_list->setIndices({});
            m_cover->setBitmap(nullptr);
            m_cover->noArt = true;
            return;
        }
        m_empty->setContent(icon::Music, L"This playlist is empty", L"Use \"Add to playlist\" on any song to fill it.");
        double total = 0;
        for (int const i : idx)
            total += snap->tracks[static_cast<size_t>(i)].durationSec;
        std::string line = std::to_string(idx.size()) + (idx.size() == 1 ? " song" : " songs");
        if (!idx.empty()) line += "  -  " + vw::FormatTotalDuration(total);
        if (!meta.empty()) line = meta + "  -  " + line;
        m_title->setText(Wide(title));
        m_meta->setText(Wide(line));
        a11y.name = Wide(title);
        m_list->a11y.name = Wide(title) + (m_d.kind == Detail::Artist ? L" albums and songs" : L" songs");
        m_list->setIndices(idx, keepScroll, std::move(playlistPositions));
        // the big picture
        ItemData d;
        if (!customArt.empty()) {
            d.imageKey = "P|" + customArt + "|320";
            d.imageLoader = [customArt] { return DecodeImageFile(vw::Widen(customArt).c_str(), 320); };
        } else if (cover >= 0 && std::cmp_less(cover, snap->tracks.size()))
            FillCover(d, snap->tracks[static_cast<size_t>(cover)], 320);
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
    std::shared_ptr<Button> m_artist, m_sort, m_direction;
    TrackSort m_sortKey = TrackSort::Title;
    bool m_sortAscending = true;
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
