// Albums, Artists, Genres and Playlists: a grid of cards; a click opens the detail page.
#include "core/App.h"
#include "ui/ArtDialogs.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/MatIcons.h"
#include "ui/Scroll.h"
#include "ui/Shell.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {

namespace {

struct Group {
    std::string title, subtitle, artistLower, titleLower;
    int coverTrack = -1;    // snapshot index of the song whose cover is shown
    std::string customArt;  // a playlist's own picture
    int count = 0, year = 0;
    int64_t added = 0;
    Detail detail;
};

enum class Kind { Albums = 0, Artists = 1, Genres = 2, Playlists = 3 };

}  // namespace

class GroupsPage : public Page {
public:
    explicit GroupsPage(Kind kind) : m_kind(kind) {
        static const wchar_t* names[] = {L"Albums", L"Artists", L"Genres", L"Playlists"};
        a11y.name = names[(int)kind];
        auto head = std::make_shared<Stack>(false);
        head->padding = Insets(28, 22, 20, 8);
        head->cross = Align::Center;
        auto titles = std::make_shared<Stack>(true);
        titles->flex = 1;
        titles->spacing = 2;
        TextStyle t;
        t.size = 28;
        t.weight = 700;
        t.trim = false;
        TextStyle s;
        s.size = 13.5f;
        s.trim = false;
        m_title = std::make_shared<Label>(names[(int)kind], t);
        m_sub = std::make_shared<Label>(L"", s, true);
        m_sub->width = 420;
        titles->add(m_title);
        titles->add(m_sub);
        head->add(titles);
        auto controls = std::make_shared<Stack>(false);
        controls->spacing = 8;
        controls->cross = Align::Center;
        if (kind == Kind::Playlists) {
            auto add = std::make_shared<Button>(L"New playlist", [this] { newPlaylist(); }, true);
            add->tooltip = L"Create an empty playlist";
            controls->add(add);
        } else {
            auto shuffle = std::make_shared<Button>(
                L"Shuffle",
                [] {
                    auto all = AllTrackIndices();
                    if (!all.empty()) Ctl().shuffleIndices(all);
                },
                true);
            shuffle->setDice(true);
            shuffle->tooltip = L"Play your whole library in a random order";
            controls->add(shuffle);
        }
        m_sortBtn = std::make_shared<Button>(L"Name", nullptr, false);
        m_sortBtn->tooltip = L"Sort by";
        Button* sb = m_sortBtn.get();
        m_sortBtn->onClick = [this, sb] {
            std::vector<MenuItem> items;
            for (int k = 0; k < (int)sortNames().size(); ++k) {
                MenuItem it;
                it.label = sortNames()[(size_t)k];
                it.glyph = SortGlyph(it.label.c_str());
                it.systemIcon = true;
                it.checked = k == m_sort;
                it.onClick = [this, k] {
                    m_sort = k;
                    recompute();
                };
                items.push_back(it);
            }
            ShowMenu(items, sb->toWindow(Point{0, sb->bounds().h + 4}));
        };
        m_dirBtn = std::make_shared<IconButton>(
            L"\xE74A", 16.0f, 40.0f,
            [this] {
                m_asc = !m_asc;
                recompute();
            },
            false, L"Segoe Fluent Icons");
        m_dirBtn->a11y.name = L"Sort direction";
        m_dirBtn->tooltip = L"Sort direction";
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
        bool circle = kind == Kind::Artists;
        m_items->create = [circle] { return std::make_shared<CoverCard>(circle); };
        m_items->bind = [this](Widget& w, int i) { bindCard(static_cast<CoverCard&>(w), i); };
        m_scroll = std::make_shared<ScrollView>();
        m_scroll->flex = 1;
        m_scroll->setContent(m_items);
        m_scroll->a11y.role = Role::List;
        m_scroll->a11y.name = names[(int)kind];
        m_scroll->bubbleText = [this](float offset) -> std::wstring {
            if (m_groups.empty()) return L"";
            float rowH = m_items->itemHeight + m_items->gapY;
            int row = std::max(0, (int)((offset - 4) / std::max(1.0f, rowH)));
            int idx = std::clamp(row * std::max(1, m_cols()), 0, (int)m_groups.size() - 1);
            if (m_sort != 0) return L"";
            return std::wstring(1, (wchar_t)JumpLetter(m_groups[(size_t)idx].title));
        };
        add(m_scroll);
        recompute();
        m_seenLib = Ctl().libSerial;
        m_seenUser = Ctl().userSerial;
    }

    void setFilter(const std::wstring& q) override {
        std::string n = vw::Lower(vw::Narrow(q));
        if (n == m_filter) return;
        m_filter = n;
        recompute();
    }
    void tick() override {
        auto& c = Ctl();
        if (m_seenLib != c.libSerial || (m_kind == Kind::Playlists && m_seenUser != c.userSerial)) {
            m_seenLib = c.libSerial;
            m_seenUser = c.userSerial;
            recompute(true);
        }
    }

private:
    int m_cols() const { return std::max(1, (int)std::floor((m_scroll->bounds().w - 12 - 24 + 4) / (190.0f + 4))); }
    const std::vector<const wchar_t*>& sortNames() const {
        static const std::vector<const wchar_t*> albums = {L"Name", L"Artist", L"Year", L"Date added"};
        static const std::vector<const wchar_t*> artists = {L"Name", L"Songs", L"Date added"};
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
        auto snap = Ctl().snap;
        if (!snap) return;
        switch (m_kind) {
        case Kind::Albums:
            for (const auto& a : snap->albums) {
                if (a.tracks.empty()) continue;
                Group g;
                g.title = a.name;
                g.subtitle = a.artist + (a.year ? "  -  " + std::to_string(a.year) : "");
                g.coverTrack = a.coverTrack;
                g.count = (int)a.tracks.size();
                g.year = a.year;
                g.added = a.latestAdded;
                g.artistLower = vw::Lower(a.artist);
                g.detail = Detail{Detail::Album, snap->tracks[(size_t)a.tracks[0]].albumKey, 0};
                m_groups.push_back(std::move(g));
            }
            break;
        case Kind::Artists:
            for (const auto& a : snap->artists) {
                Group g;
                g.title = a.name;
                g.subtitle = std::to_string(a.albumCount) + (a.albumCount == 1 ? " album" : " albums") + "  -  " +
                             std::to_string(a.tracks.size()) + " songs";
                g.coverTrack = a.coverTrack;
                g.count = (int)a.tracks.size();
                g.added = a.latestAdded;
                g.detail = Detail{Detail::Artist, a.name, 0};
                m_groups.push_back(std::move(g));
            }
            break;
        case Kind::Genres:
            for (const auto& a : snap->genres) {
                Group g;
                g.title = a.name;
                g.subtitle = std::to_string(a.tracks.size()) + " songs";
                g.coverTrack = a.coverTrack;
                g.count = (int)a.tracks.size();
                g.added = a.latestAdded;
                g.detail = Detail{Detail::Genre, a.name, 0};
                m_groups.push_back(std::move(g));
            }
            break;
        case Kind::Playlists:
            for (const auto& p : Ctl().user.playlists) {
                Group g;
                g.title = p.name;
                g.subtitle = std::to_string(p.tracks.size()) + (p.tracks.size() == 1 ? " song" : " songs");
                g.count = (int)p.tracks.size();
                g.customArt = p.customArt;
                int ci = p.coverTrack ? snap->indexOf(p.coverTrack) : -1;
                if (ci < 0 && !p.tracks.empty()) ci = snap->indexOf(p.tracks.front());
                g.coverTrack = ci;
                g.detail = Detail{Detail::Playlist, "", p.id};
                m_groups.push_back(std::move(g));
            }
            break;
        }
        for (auto& g : m_groups)
            g.titleLower = vw::Lower(g.title);
        if (!m_filter.empty())
            m_groups.erase(std::remove_if(m_groups.begin(), m_groups.end(),
                                          [&](const Group& g) {
                                              return !vw::ContainsNoCase(g.titleLower, m_filter) &&
                                                     !vw::ContainsNoCase(vw::Lower(g.subtitle), m_filter);
                                          }),
                           m_groups.end());
        std::stable_sort(m_groups.begin(), m_groups.end(), [&](const Group& a, const Group& b) {
            int c = 0;
            const wchar_t* name = sortNames()[(size_t)std::min(m_sort, (int)sortNames().size() - 1)];
            if (!wcscmp(name, L"Name"))
                c = vw::CompareNoCase(a.title, b.title);
            else if (!wcscmp(name, L"Artist")) {
                c = a.artistLower.compare(b.artistLower);
                if (!c) c = vw::CompareNoCase(a.title, b.title);
            } else if (!wcscmp(name, L"Year")) {
                c = a.year < b.year ? -1 : (a.year > b.year ? 1 : vw::CompareNoCase(a.title, b.title));
            } else if (!wcscmp(name, L"Songs")) {
                c = a.count < b.count ? -1 : (a.count > b.count ? 1 : vw::CompareNoCase(a.title, b.title));
            } else if (!wcscmp(name, L"Date added")) {
                c = a.added < b.added ? -1 : (a.added > b.added ? 1 : vw::CompareNoCase(a.title, b.title));
            }
            return m_asc ? c < 0 : c > 0;
        });
    }

    void recompute(bool keepScroll = false) {
        build();
        float off = m_scroll->offset();
        m_items->setCount((int)m_groups.size());
        m_scroll->scrollTo(keepScroll ? off : 0, false);
        m_sortBtn->setLabel(sortNames()[(size_t)std::min(m_sort, (int)sortNames().size() - 1)]);
        m_dirBtn->setGlyph(m_asc ? L"\xE74A" : L"\xE74B");
        static const char* unit[] = {"album", "artist", "genre", "playlist"};
        std::string s = std::to_string(m_groups.size()) + " " + unit[(int)m_kind] + (m_groups.size() == 1 ? "" : "s");
        if (m_kind == Kind::Playlists && m_groups.empty() && m_filter.empty()) s = "No playlists yet";
        m_sub->setTextNoLayout(Wide(s));
        invalidateLayout();
    }

    void bindCard(CoverCard& card, int i) {
        if (i < 0 || i >= (int)m_groups.size() || !Ctl().snap) return;
        const Group& g = m_groups[(size_t)i];
        ItemData d;
        d.title = Wide(g.title);
        d.subtitle = Wide(g.subtitle);
        if (!g.customArt.empty()) {
            std::string path = g.customArt;
            d.imageKey = "P|" + path + "|256";
            d.imageLoader = [path] { return DecodeImageFile(vw::Widen(path).c_str(), 256); };
        } else if (g.coverTrack >= 0 && g.coverTrack < (int)Ctl().snap->tracks.size()) {
            FillCover(d, Ctl().snap->tracks[(size_t)g.coverTrack], 256);
        }
        card.setData(d);
        Detail det = g.detail;
        card.onClick = [det] { OpenDetail(det); };
        if (m_kind == Kind::Playlists) {
            uint64_t id = det.id;
            std::wstring name = Wide(g.title);
            card.onContext = [this, id, name](Point at) {
                std::vector<MenuItem> items;
                items.push_back({L"Play", mat::Play, L"", [id] { playPlaylist(id, false); }});
                items.push_back({L"Shuffle", mat::Shuffle, L"", [id] { playPlaylist(id, true); }});
                MenuItem sep;
                sep.separator = true;
                items.push_back(sep);
                items.push_back({L"Change artwork...", L"", L"", [id] { ShowPlaylistArtwork(id); }});
                items.push_back({L"Rename", L"", L"", [id, name] {
                                     ShowTextDialog(L"Rename playlist", L"Playlist name", name, L"Rename",
                                                    [id](const std::wstring& n) {
                                                        Ctl().user.renamePlaylist(id, vw::Narrow(n));
                                                        Ctl().notifyUserChanged();
                                                    });
                                 }});
                items.push_back({L"Delete", L"", L"", [id, name] {
                                     ShowDialog(L"Delete playlist?",
                                                L"\"" + name + L"\" will be removed. Your songs stay in the library.",
                                                {{L"Cancel", false, nullptr}, {L"Delete", true, [id] {
                                                                                   Ctl().user.deletePlaylist(id);
                                                                                   Ctl().notifyUserChanged();
                                                                                   H()->showToast(L"Playlist deleted");
                                                                               }}});
                                 }});
                ShowMenu(items, at);
            };
        } else
            card.onContext = nullptr;
    }

    static void playPlaylist(uint64_t id, bool shuffle) {
        if (auto* pl = Ctl().user.findPlaylist(id))
            if (!pl->tracks.empty()) Ctl().playIds(pl->tracks, 0, shuffle);
    }

    void newPlaylist() {
        ShowTextDialog(L"New playlist", L"Playlist name", L"", L"Create", [](const std::wstring& name) {
            std::string n = vw::Narrow(name);
            if (Ctl().user.playlistNameTaken(n)) {
                H()->showToast(L"A playlist with that name already exists");
                return;
            }
            Ctl().user.createPlaylist(n);
            Ctl().notifyUserChanged();
        });
    }

    Kind m_kind;
    std::shared_ptr<Label> m_title, m_sub;
    std::shared_ptr<Button> m_sortBtn;
    std::shared_ptr<IconButton> m_dirBtn;
    std::shared_ptr<VirtualItems> m_items;
    std::shared_ptr<ScrollView> m_scroll;
    std::vector<Group> m_groups;
    int m_sort = 0;
    bool m_asc = true;
    std::string m_filter;
    uint64_t m_seenLib = 0, m_seenUser = 0;
};

std::shared_ptr<Page> MakeGroupsPage(int kind) {
    return std::make_shared<GroupsPage>((Kind)kind);
}

}  // namespace cr
