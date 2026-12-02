// The Tracks page (every song) and the Favourites page (the hearted songs, with the 5-second un-favourite countdown).
#include "core/App.h"
#include "core/Pickers.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/EmptyState.h"
#include "ui/Icons.h"
#include "ui/MatIcons.h"
#include "ui/Shell.h"
#include "ui/TrackList.h"
#include "ui/TrackSortControls.h"
#include "util/Text.h"

#include <unordered_map>
#include <utility>

namespace cr {

namespace {

class TracksPage : public Page {
public:
    explicit TracksPage(bool favourites) : m_favs(favourites) {
        a11y.name = favourites ? L"Favourites" : L"Tracks";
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
        m_title = std::make_shared<Label>(favourites ? L"Favourites" : L"Tracks", t);
        m_sub = std::make_shared<Label>(L"", s, true);
        m_sub->width = 520;
        titles->add(m_title);
        titles->add(m_sub);
        head->add(titles);
        auto const controls = std::make_shared<Stack>(false);
        controls->spacing = 8;
        controls->cross = Align::Center;
        auto const shuffle = std::make_shared<Button>(
            L"Shuffle",
            [this] {
                if (!m_idx.empty()) Ctl().shuffleIndices(m_idx);
            },
            true);
        shuffle->setDice(true);
        shuffle->a11y.name = L"Shuffle";
        shuffle->tooltip = L"Play a random song and keep shuffling";
        m_sortBtn = std::make_shared<TrackSortButton>(
            [this] {
                ShowTrackSortMenu(*m_sortBtn, m_key, [this](TrackSort key) {
                    m_key = key;
                    recompute();
                });
            },
            false);
        m_dirBtn = std::make_shared<TrackSortButton>(
            [this] {
                m_asc = !m_asc;
                recompute();
            },
            true);
        controls->add(shuffle);
        controls->add(m_sortBtn);
        controls->add(m_dirBtn);
        head->add(controls);
        add(head);

        m_list = std::make_shared<TrackList>();
        m_list->a11y.name = m_title->text();
        if (favourites) {
            m_list->showHeart = true;
            m_list->onHeart = [this](vw::TrackId id) { toggleCountdown(id); };
            m_list->ringStart = [this](vw::TrackId id) {
                auto const it = m_pending.find(id);
                return it == m_pending.end() ? 0.0 : it->second;
            };
        }
        m_list->bubbleFor = [this](int pos) -> std::wstring {
            if (!Ctl().snap || pos < 0 || std::cmp_greater_equal(pos, m_list->indices().size())) return L"";
            const vw::Track& t = Ctl().snap->tracks[static_cast<size_t>(m_list->indices()[static_cast<size_t>(pos)])];
            return {1, static_cast<wchar_t>(JumpLetter(m_key == TrackSort::Artist ? t.primaryArtist : t.title))};
        };
        add(m_list);
        auto const folder = std::make_shared<Button>(
            L"Add music folder",
            [] {
                auto const paths = PickPaths(H()->hwnd(), true, false);
                if (!paths.empty()) Ctl().addLibraryFolder(vw::Narrow(paths.front()));
            },
            true);
        auto const open = std::make_shared<Button>(L"Open files", [] {
            auto const paths = PickPaths(H()->hwnd(), false, true);
            std::vector<std::string> files;
            files.reserve(paths.size());
            for (auto const& path : paths)
                files.push_back(vw::Narrow(path));
            if (!files.empty()) Ctl().openPaths(files);
        });
        std::vector<std::shared_ptr<Widget>> actions;
        if (!favourites) actions = {folder, open};
        m_empty = std::make_shared<EmptyState>(icon::Music, L"", L"", actions);
        add(m_empty);
        recompute();
        m_seenLib = Ctl().libSerial;
        m_seenUser = Ctl().userSerial;
        m_seenTrack = Ctl().trackSerial;
    }

    void setFilter(const std::wstring& q) override {
        std::string const n = vw::Lower(vw::Narrow(q));
        if (n == m_filter) return;
        m_filter = n;
        recompute();
    }

    void shown() override { tick(); }

    void tick() override {
        const auto& c = Ctl();
        if (m_seenLib != c.libSerial) {
            m_seenLib = c.libSerial;
            m_seenUser = c.userSerial;
            m_seenTrack = c.trackSerial;
            recompute();
            return;
        }
        if (m_favs && m_seenUser != c.userSerial) {
            m_seenUser = c.userSerial;
            recompute(true);
        } else if (m_seenTrack != c.trackSerial || m_seenUser != c.userSerial) {
            m_seenTrack = c.trackSerial;
            m_seenUser = c.userSerial;
            m_list->rebind();
        }
        if (!m_pending.empty()) {  // un-favourites whose five seconds are up
            double const now = NowMs();
            std::vector<vw::TrackId> due;
            for (auto const& kv : m_pending)
                if (now - kv.second >= TrackRow::kRingMs) due.push_back(kv.first);
            for (auto const id : due)
                finishCountdown(id);
        }
        if (!m_favs && m_scanning != c.lib.scanning()) {
            updateEmpty();
            updateSubtitle();
        }
        if (!m_favs && c.lib.scanning()) updateSubtitle();
    }

private:
    void toggleCountdown(vw::TrackId id) {
        auto const it = m_pending.find(id);
        if (it != m_pending.end())
            m_pending.erase(it);  // clicked again in time: it stays a favourite
        else
            m_pending[id] = NowMs();
        m_list->rebind();
    }

    void finishCountdown(vw::TrackId id) {
        m_pending.erase(id);
        auto& controller = Ctl();
        if (!controller.user.isFavourite(id)) return;
        auto const position = std::ranges::find_if(m_idx, [&](int index) {
            return controller.snap && controller.snap->tracks[static_cast<size_t>(index)].id == id;
        });
        int const next = static_cast<int>(position - m_idx.begin());
        bool const advance = controller.hasCur && controller.cur.id == id && position != m_idx.end();
        controller.toggleFavourite(id);
        if (!advance) return;
        std::vector<int> remaining;
        for (int const index : m_idx)
            if (controller.user.isFavourite(controller.snap->tracks[static_cast<size_t>(index)].id))
                remaining.push_back(index);
        if (!remaining.empty())
            controller.playIndices(remaining, std::min(next, static_cast<int>(remaining.size()) - 1));
    }

    void recompute(bool keepScroll = false) {
        std::vector<int> src;
        if (m_favs) {
            if (Ctl().snap) {
                const auto& tr = Ctl().snap->tracks;
                for (size_t i = 0; i < tr.size(); ++i)
                    if (Ctl().user.isFavourite(tr[i].id)) src.push_back(static_cast<int>(i));
            }
        } else
            src = AllTrackIndices();
        if (!m_filter.empty() && Ctl().snap) {
            std::vector<int> f;
            const auto& tr = Ctl().snap->tracks;
            for (int const i : src) {
                const vw::Track& t = tr[static_cast<size_t>(i)];
                if (vw::ContainsNoCase(vw::Lower(t.title), m_filter) ||
                    vw::ContainsNoCase(vw::Lower(t.artist), m_filter) ||
                    vw::ContainsNoCase(vw::Lower(t.album), m_filter))
                    f.push_back(i);
            }
            src.swap(f);
        }
        m_idx = SortedTracks(src, m_key, m_asc);
        m_list->setIndices(m_idx, keepScroll);
        UpdateTrackSortButtons(*m_sortBtn, *m_dirBtn, m_key, m_asc);
        updateSubtitle();
        updateEmpty();
        invalidateLayout();
    }

    void updateEmpty() {
        m_scanning = Ctl().lib.scanning();
        if (m_favs)
            m_empty->setContent(icon::Heart, L"No favourites yet",
                                L"Favourite a song from the Now Playing screen or its menu and it will show up here.");
        else
            m_empty->setContent(icon::Music, m_scanning ? L"Scanning your music..." : L"Your library is empty",
                                m_scanning
                                    ? L"Songs appear here as they are found."
                                    : L"Add the folder that holds your music, or drop audio files onto the window.");
        m_empty->setActionsVisible(!m_favs && !m_scanning);
        SetPageSectionVisible(*m_list, !m_idx.empty());
        SetPageSectionVisible(*m_empty, m_idx.empty());
    }

    void updateSubtitle() {
        double total = 0;
        if (Ctl().snap)
            for (int const i : m_idx)
                total += Ctl().snap->tracks[static_cast<size_t>(i)].durationSec;
        std::string sub = std::to_string(m_idx.size()) + (m_idx.size() == 1 ? " song" : " songs");
        if (!m_idx.empty()) sub += "  -  " + vw::FormatTotalDuration(total);
        if (!m_filter.empty()) sub += "  -  matching your search";
        if (!m_favs && Ctl().lib.scanning())
            sub +=
                "  -  scanning " + std::to_string(Ctl().lib.scanDone()) + " / " + std::to_string(Ctl().lib.scanTotal());
        if (m_favs && m_idx.empty() && m_filter.empty()) sub = "Hearted songs show up here";
        m_sub->setTextNoLayout(Wide(sub));
    }

    bool m_favs;
    bool m_scanning = false;
    std::shared_ptr<EmptyState> m_empty;
    std::shared_ptr<Label> m_title, m_sub;
    std::shared_ptr<Button> m_sortBtn, m_dirBtn;
    std::shared_ptr<TrackList> m_list;
    std::vector<int> m_idx;
    TrackSort m_key = TrackSort::Title;
    bool m_asc = true;
    std::string m_filter;
    std::unordered_map<vw::TrackId, double> m_pending;  // favourites being un-favourited: when the countdown began
    uint64_t m_seenLib = 0, m_seenUser = 0, m_seenTrack = 0;
};

}  // namespace

std::shared_ptr<Page> MakeTracksPage(bool favourites) {
    return std::make_shared<TracksPage>(favourites);
}

}  // namespace cr
