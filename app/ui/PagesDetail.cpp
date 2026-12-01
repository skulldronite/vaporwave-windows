// The detail pages: one album, artist, genre or playlist, with its songs.
#include "core/App.h"
#include "ui/ArtDialogs.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Shell.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <utility>

namespace cr {

namespace {

class DetailPage : public Page {
public:
    DetailPage(const Detail& d, std::function<void()> back) : m_d(d) {
        auto const head = std::make_shared<Stack>(false);
        head->padding = Insets(16, 16, 24, 8);
        head->cross = Align::Center;
        head->spacing = 8;
        auto const backBtn =
            std::make_shared<IconButton>(L"\xE72B", 18.0f, 40.0f, std::move(back), false, L"Segoe Fluent Icons");
        backBtn->a11y.name = L"Back";
        backBtn->tooltip = L"Back";
        head->add(backBtn);
        m_cover = std::make_shared<ImageView>(d.kind == Detail::Artist ? 74.0f : 16.0f);
        m_cover->circle = d.kind == Detail::Artist;
        m_cover->width = 148;
        m_cover->height = 148;
        m_cover->margin = Insets(8, 0, 12, 0);
        head->add(m_cover);
        auto const col = std::make_shared<Stack>(true);
        col->flex = 1;
        col->spacing = 4;
        col->centerMain = true;
        TextStyle k;
        k.size = 11.5f;
        k.weight = 700;
        k.trim = false;
        TextStyle t;
        t.size = 32;
        t.weight = 700;
        TextStyle s;
        s.size = 14;
        s.trim = false;
        static const wchar_t* kinds[] = {L"ALBUM", L"ARTIST", L"GENRE", L"PLAYLIST"};
        col->add(std::make_shared<Label>(kinds[static_cast<size_t>(d.kind)], k, true));
        m_title = std::make_shared<Label>(L"", t);
        m_meta = std::make_shared<Label>(L"", s, true);
        col->add(m_title);
        col->add(m_meta);
        head->add(col);
        auto const buttons = std::make_shared<Stack>(false);
        buttons->spacing = 8;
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
        buttons->add(shuffle);
        if (d.kind == Detail::Playlist) {
            uint64_t const pid = d.id;
            auto const art = std::make_shared<Button>(L"Artwork", [pid] { ShowPlaylistArtwork(pid); }, false);
            art->tooltip = L"Change the playlist's picture";
            buttons->add(art);
        }
        head->add(buttons);
        add(head);

        m_list = std::make_shared<TrackList>();
        m_list->hideGoTo = d.kind == Detail::Album;
        if (d.kind == Detail::Playlist) m_list->playlistId = d.id;
        add(m_list);
        build();
        m_seenLib = Ctl().libSerial;
        m_seenUser = Ctl().userSerial;
        m_seenTrack = Ctl().trackSerial;
    }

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
        std::vector<int> idx;
        std::vector<size_t> playlistPositions;
        std::string title, meta;
        int cover = -1;
        std::string customArt;
        switch (m_d.kind) {
        case Detail::Album:
            for (const auto& a : snap->albums)
                if (!a.tracks.empty() && snap->tracks[static_cast<size_t>(a.tracks[0])].albumKey == m_d.key) {
                    idx = OrderedAlbumTracks(a);
                    title = a.name;
                    meta = a.artist + ((a.year != 0) ? "  -  " + std::to_string(a.year) : "");
                    cover = a.coverTrack;
                    break;
                }
            break;
        case Detail::Artist:
            for (const auto& a : snap->artists)
                if (a.name == m_d.key) {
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
                    idx = SortedTracks(g.tracks, TrackSort::Title, true);
                    title = g.name;
                    cover = g.coverTrack;
                    break;
                }
            break;
        case Detail::Playlist:
            if (auto const* pl = Ctl().user.findPlaylist(m_d.id)) {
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
        double total = 0;
        for (int const i : idx)
            total += snap->tracks[static_cast<size_t>(i)].durationSec;
        std::string line = std::to_string(idx.size()) + (idx.size() == 1 ? " song" : " songs");
        if (!idx.empty()) line += "  -  " + vw::FormatTotalDuration(total);
        if (!meta.empty()) line = meta + "  -  " + line;
        m_title->setText(Wide(title));
        m_meta->setText(Wide(line));
        a11y.name = Wide(title);
        m_list->a11y.name = Wide(title) + L" songs";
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
            else
                H()->images().request(key, d.imageLoader, [wk, key = key]() {
                    if (auto const v = wk.lock()) v->setBitmap(H()->images().peek(key));
                });
        }
        invalidateLayout();
    }

    Detail m_d;
    std::shared_ptr<ImageView> m_cover;
    std::shared_ptr<Label> m_title, m_meta;
    std::shared_ptr<TrackList> m_list;
    uint64_t m_seenLib = 0, m_seenUser = 0, m_seenTrack = 0;
};

}  // namespace

std::shared_ptr<Page> MakeDetailPage(const Detail& d, std::function<void()> back) {
    return std::make_shared<DetailPage>(d, std::move(back));
}

}  // namespace cr
