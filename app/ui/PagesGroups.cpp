// Albums, Artists, Genres and Playlists: a grid of cards; a click opens the detail page.
#include "core/App.h"
#include "ui/ArtDialogs.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/EmptyState.h"
#include "ui/GroupActions.h"
#include "ui/Icons.h"
#include "ui/PlaylistActions.h"
#include "ui/Scroll.h"
#include "ui/Shell.h"
#include "ui/Spotlights.h"
#include "ui/TrackSections.h"
#include "ui/TrackSortControls.h"
#include "util/Text.h"

#include <algorithm>
#include <utility>

namespace cr {

namespace {

struct Group {
    std::string title, subtitle, artistLower, titleLower;
    int coverTrack = -1;    // snapshot index of the song whose cover is shown
    std::string customArt;  // a playlist's own picture
    int count = 0, albumCount = 0, year = 0;
    int64_t added = 0;
    Detail detail;
};

enum class Kind : std::uint8_t { Albums = 0, Artists = 1, Genres = 2, Playlists = 3 };

}  // namespace

namespace {

class GroupsPage : public Page {
public:
    explicit GroupsPage(Kind kind) : m_kind(kind) {
        static const wchar_t* names[] = {L"Albums", L"Artists", L"Genres", L"Playlists"};
        a11y.name = names[static_cast<int>(kind)];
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
            auto const add = std::make_shared<Button>(L"New playlist", [this] { newPlaylist(); }, true);
            add->tooltip = L"Create an empty playlist";
            controls->add(add);
        } else {
            auto const shuffle = std::make_shared<Button>(
                L"Shuffle",
                [] {
                    auto const all = AllTrackIndices();
                    if (!all.empty()) Ctl().shuffleIndices(all);
                },
                true);
            shuffle->setDice(true);
            shuffle->tooltip = L"Play your whole library in a random order";
            controls->add(shuffle);
        }
        m_sortBtn = std::make_shared<TrackSortButton>(nullptr, false);
        m_sortBtn->tooltip = L"Sort by";
        Button const* sb = m_sortBtn.get();
        m_sortBtn->onClick = [this, sb] {
            std::vector<MenuItem> items;
            for (int k = 0; std::cmp_less(k, sortNames().size()); ++k) {
                MenuItem it;
                it.label = sortNames()[static_cast<size_t>(k)];
                it.glyph = SortGlyph(it.label.c_str());
                if (it.label == L"Most Tracks") it.glyph = icon::Up;
                if (it.label == L"Least Tracks") it.glyph = icon::Down;
                if (it.label == L"Albums") it.glyph = icon::Album;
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
            int const idx = std::clamp(row * std::max(1, m_cols()), 0, static_cast<int>(m_groups.size()) - 1);
            Group const& group = m_groups[static_cast<size_t>(idx)];
            if (m_kind == Kind::Albums && m_sort == 1) return {1, static_cast<wchar_t>(JumpLetter(group.artistLower))};
            return m_sort == 0 ? std::wstring(1, static_cast<wchar_t>(JumpLetter(group.title))) : L"";
        };
        add(m_scroll);
        static const wchar_t* glyphs[] = {icon::Album, icon::Artist, icon::Genre, icon::Playlist};
        bool const playlists = kind == Kind::Playlists;
        m_empty = std::make_shared<EmptyState>(
            glyphs[static_cast<size_t>(kind)], playlists ? L"No playlists yet" : L"Nothing here yet",
            playlists ? L"Create one here, or use \"Add to playlist\" on any song."
                      : L"Add your music folder in Settings and your library will fill in.");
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
            m_leading->add(std::make_shared<Label>(L"Your playlists", heading));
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
        return std::max(1, static_cast<int>(std::floor((m_scroll->bounds().w - 12 - 24 + 4) / (190.0f + 4))));
    }
    const std::vector<const wchar_t*>& sortNames() const {
        static const std::vector<const wchar_t*> albums = {L"Name",       L"Artist",      L"Year",
                                                           L"Date added", L"Most Tracks", L"Least Tracks"};
        static const std::vector<const wchar_t*> artists = {L"Name", L"Songs", L"Date added", L"Albums"};
        static const std::vector<const wchar_t*> genres = {L"Name", L"Songs"};
        static const std::vector<const wchar_t*> lists = {L"Name", L"Songs"};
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

    void build() {
        m_groups.clear();
        auto const snap = Ctl().snap;
        if (!snap) return;
        switch (m_kind) {
        case Kind::Albums:
            for (const auto& a : snap->albums) {
                if (a.tracks.empty()) continue;
                Group g;
                g.title = a.name;
                g.subtitle = a.artist + ((a.year != 0) ? "  -  " + std::to_string(a.year) : "");
                g.coverTrack = a.coverTrack;
                g.count = static_cast<int>(a.tracks.size());
                g.year = a.year;
                g.added = a.latestAdded;
                g.artistLower = vw::Lower(a.artist);
                g.detail = Detail{
                    .kind = Detail::Album, .key = snap->tracks[static_cast<size_t>(a.tracks[0])].albumKey, .id = 0};
                m_groups.push_back(std::move(g));
            }
            break;
        case Kind::Artists:
            for (const auto& a : snap->artists) {
                Group g;
                g.title = a.name;
                g.subtitle = std::to_string(a.albumCount) + (a.albumCount == 1 ? " album" : " albums") + "  -  " +
                             std::to_string(a.tracks.size()) + (a.tracks.size() == 1 ? " song" : " songs");
                g.coverTrack = a.coverTrack;
                g.count = static_cast<int>(a.tracks.size());
                g.albumCount = a.albumCount;
                g.added = a.latestAdded;
                g.detail = Detail{.kind = Detail::Artist, .key = a.name, .id = 0};
                m_groups.push_back(std::move(g));
            }
            break;
        case Kind::Genres:
            for (const auto& a : snap->genres) {
                Group g;
                g.title = a.name;
                g.subtitle = std::to_string(a.tracks.size()) + (a.tracks.size() == 1 ? " song" : " songs");
                g.coverTrack = a.coverTrack;
                g.count = static_cast<int>(a.tracks.size());
                g.added = a.latestAdded;
                g.detail = Detail{.kind = Detail::Genre, .key = a.name, .id = 0};
                m_groups.push_back(std::move(g));
            }
            break;
        case Kind::Playlists:
            for (const auto& p : Ctl().user.playlists) {
                Group g;
                g.title = p.name;
                g.subtitle = std::to_string(p.tracks.size()) + (p.tracks.size() == 1 ? " song" : " songs");
                g.count = static_cast<int>(p.tracks.size());
                double duration = 0;
                int first = -1;
                for (auto const id : p.tracks) {
                    int const index = snap->indexOf(id);
                    if (index < 0) continue;
                    duration += snap->tracks[static_cast<size_t>(index)].durationSec;
                    if (first < 0) first = index;
                }
                if (duration > 0) g.subtitle += "  -  " + vw::FormatTotalDuration(duration);
                g.customArt = p.customArt;
                int ci = (p.coverTrack != 0u) ? snap->indexOf(p.coverTrack) : -1;
                if (ci < 0) ci = first;
                g.coverTrack = ci;
                g.detail = Detail{.kind = Detail::Playlist, .key = "", .id = p.id};
                m_groups.push_back(std::move(g));
            }
            break;
        }
        for (auto& g : m_groups)
            g.titleLower = vw::Lower(g.title);
        if (!m_filter.empty())
            m_groups.erase(std::ranges::remove_if(m_groups,
                                                  [&](const Group& g) {
                                                      return !vw::ContainsNoCase(g.titleLower, m_filter) &&
                                                             !vw::ContainsNoCase(vw::Lower(g.subtitle), m_filter);
                                                  })
                               .begin(),
                           m_groups.end());
        std::ranges::stable_sort(m_groups, [&](const Group& a, const Group& b) {
            int c = 0;
            const wchar_t* name =
                sortNames()[static_cast<size_t>(std::min(m_sort, static_cast<int>(sortNames().size()) - 1))];
            if (!wcscmp(name, L"Name"))
                c = vw::CompareNoCase(a.title, b.title);
            else if (!wcscmp(name, L"Artist")) {
                c = a.artistLower.compare(b.artistLower);
                if (!c) c = vw::CompareNoCase(a.title, b.title);
            } else if (!wcscmp(name, L"Year")) {
                if (a.year != b.year)
                    c = a.year < b.year ? -1 : 1;
                else
                    c = vw::CompareNoCase(a.title, b.title);
            } else if (!wcscmp(name, L"Most Tracks") || !wcscmp(name, L"Least Tracks")) {
                if (a.count == b.count) return vw::CompareNoCase(a.title, b.title) < 0;
                return !wcscmp(name, L"Most Tracks") ? a.count > b.count : a.count < b.count;
            } else if (!wcscmp(name, L"Albums")) {
                if (a.albumCount != b.albumCount)
                    c = a.albumCount > b.albumCount ? -1 : 1;
                else
                    c = vw::CompareNoCase(a.title, b.title);
            } else if (!wcscmp(name, L"Songs")) {
                if (a.count != b.count)
                    c = a.count < b.count ? -1 : 1;
                else
                    c = vw::CompareNoCase(a.title, b.title);
            } else if (!wcscmp(name, L"Date added")) {
                if (a.added != b.added)
                    c = a.added < b.added ? -1 : 1;
                else
                    c = vw::CompareNoCase(a.title, b.title);
            }
            return m_asc ? c < 0 : c > 0;
        });
    }

    void recompute(bool keepScroll = false) {
        build();
        float const off = m_scroll->offset();
        m_items->setCount(static_cast<int>(m_groups.size()));
        m_scroll->scrollTo(keepScroll ? off : 0, false);
        std::wstring const sort = sortNames()[static_cast<size_t>(m_sort)];
        bool const fixed = m_kind == Kind::Albums && m_sort >= 4;
        SetPageSectionVisible(*m_dirBtn, !fixed);
        bool const count = sort == L"Songs" || sort == L"Albums";
        bool const mostFirst = sort == L"Albums" ? m_asc : !m_asc;
        std::wstring order = m_asc ? L"A to Z" : L"Z to A";
        if (count)
            order = mostFirst ? L"Most first" : L"Least first";
        else if (sort == L"Year" || sort == L"Date added")
            order = m_asc ? L"Oldest first" : L"Newest first";
        UpdateSortButtons(*m_sortBtn, *m_dirBtn, sort, order, m_asc);
        static const char* unit[] = {"album", "artist", "genre", "playlist"};
        std::string s =
            std::to_string(m_groups.size()) + " " + unit[static_cast<int>(m_kind)] + (m_groups.size() == 1 ? "" : "s");
        if (m_kind == Kind::Playlists && m_groups.empty() && m_filter.empty()) s = "No playlists yet";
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
        if (!g.customArt.empty()) {
            std::string const path = g.customArt;
            d.imageKey = "P|" + path + "|256";
            d.imageLoader = [path = path] { return DecodeImageFile(vw::Widen(path).c_str(), 256); };
        } else if (g.coverTrack >= 0 && std::cmp_less(g.coverTrack, Ctl().snap->tracks.size())) {
            FillCover(d, Ctl().snap->tracks[static_cast<size_t>(g.coverTrack)], 256);
        }
        card.setData(d);
        Detail const det = g.detail;
        card.onClick = [detail = det] { OpenDetail(detail); };
        card.setPlayAction(m_kind == Kind::Playlists ? [id = det.id] { PlayPlaylist(id); }
                                                     : std::function<void()>{[detail = det] { PlayGroup(detail); }});
        if (m_kind == Kind::Playlists) {
            uint64_t const id = det.id;
            card.onContext = [id](Point at) {
                ShowMenu({{.label = L"Play",
                           .glyph = icon::Play,
                           .shortcut = L"",
                           .onClick = [id] { PlayPlaylist(id); },
                           .systemIcon = true},
                          {.label = L"Shuffle",
                           .glyph = icon::Shuffle,
                           .shortcut = L"",
                           .onClick = [id] { PlayPlaylist(id, true); },
                           .systemIcon = true},
                          {.separator = true},
                          {.label = L"Change artwork...",
                           .glyph = icon::Edit,
                           .shortcut = L"",
                           .onClick = [id] { ShowPlaylistArtwork(id); },
                           .systemIcon = true},
                          {.label = L"Rename",
                           .glyph = icon::Edit,
                           .shortcut = L"",
                           .onClick = [id] { RenamePlaylist(id); },
                           .systemIcon = true},
                          {.label = L"Delete",
                           .glyph = icon::Delete,
                           .shortcut = L"",
                           .onClick = [id] { DeletePlaylist(id); },
                           .systemIcon = true}},
                         at);
            };
        } else
            card.onContext = [detail = det](Point at) { ShowGroupMenu(detail, at); };
    }

    static void newPlaylist() {
        ShowTextDialog(L"New playlist", L"Playlist name", L"", L"Create", [](const std::wstring& name) {
            std::string const n = vw::Narrow(name);
            if (Ctl().user.playlistNameTaken(n)) {
                H()->showToast(L"A playlist with that name already exists");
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
