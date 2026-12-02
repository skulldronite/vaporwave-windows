#include "core/App.h"
#include "ui/Automation.h"
#include "ui/Icons.h"
#include "ui/Shell.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <algorithm>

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
    float layout(float availableWidth, bool arrange) {
        float const room = std::max(1.0f, availableWidth - 48);
        Size const ts = titles->desired(Size{.w = room, .h = 100});
        float actionWidth = 0;
        for (auto const& action : actions)
            actionWidth += action->desired(Size{.w = room, .h = 100}).w + 6;
        bool const wide = room >= actionWidth + 320;
        float const titleWidth = wide ? room - actionWidth - 12 : room;
        float x = wide ? availableWidth - 20 - actionWidth : 28;
        float y = wide ? 26 : 22 + ts.h + 12;
        float rowHeight = 0;
        if (arrange) titles->arrange(Rect{.x = 28, .y = 22, .w = titleWidth, .h = ts.h});
        for (auto const& action : actions) {
            Size const size = action->desired(Size{.w = room, .h = 100});
            if (x > 28 && x + size.w > availableWidth - 20) {
                x = 28;
                y += rowHeight + 6;
                rowHeight = 0;
            }
            if (arrange) action->arrange(Rect{.x = x, .y = y, .w = std::min(room, size.w), .h = size.h});
            x += size.w + 6;
            rowHeight = std::max(rowHeight, size.h);
        }
        return std::max(y + rowHeight, 22 + ts.h) + 8;
    }
};

class SearchEmpty : public Widget {
public:
    explicit SearchEmpty(const std::wstring& query) {
        TextStyle glyph;
        glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
        glyph.size = 52;
        glyph.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        auto const icon = std::make_shared<Label>(icon::Search, glyph, true);
        TextStyle title;
        title.size = 20;
        title.weight = 650;
        title.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        TextStyle note;
        note.size = 14;
        note.trim = false;
        note.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        auto const text = std::make_shared<Stack>(true);
        text->spacing = 12;
        text->cross = Align::Stretch;
        text->add(icon);
        text->add(std::make_shared<Label>(L"No songs match", title));
        text->add(std::make_shared<Label>(L"Nothing found for \"" + query + L"\". Try fewer or different words.", note,
                                          true));
        add(text);
        flex = 1;
    }
    void arrange(Rect r) override {
        m_bounds = r;
        float const textWidth = std::min(420.0f, std::max(1.0f, r.w - 40));
        Size const size = m_kids.front()->desired(Size{.w = textWidth, .h = r.h});
        m_kids.front()->arrange(
            Rect{.x = (r.w - textWidth) / 2, .y = std::max(8.0f, (r.h - size.h) / 2), .w = textWidth, .h = size.h});
    }
};

class SearchSortButton : public Button {
public:
    SearchSortButton(std::function<void()> click, bool direction)
        : Button(L"", std::move(click)), m_direction(direction) {
        style.size = 13.5f;
        style.weight = 500;
    }
    void paint(Painter& p) override {
        if (m_direction) p.fillRound(localBounds(), m_bounds.h / 2, Pal().primaryFaint);
        Button::paint(p);
        if (m_direction) {
            p.strokeRound(localBounds(), m_bounds.h / 2, 1, Pal().primarySoft);
            return;
        }
        TextStyle glyph;
        glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
        glyph.size = 14;
        p.drawText(p.text().layout(icon::Sort, glyph, 20, 22).Get(), Point{.x = 12, .y = 12}, Pal().textDim);
        glyph.size = 10;
        p.drawText(p.text().layout(icon::Down, glyph, 14, 20).Get(), Point{.x = m_bounds.w - 23, .y = 14},
                   Pal().textDim);
    }

private:
    bool m_direction;
};

class SearchPage : public Page {
public:
    SearchPage() {
        a11y.name = L"Search";
        auto const head = std::make_shared<SearchHeader>();
        auto const titles = std::make_shared<Stack>(true);
        titles->cross = Align::Stretch;
        titles->spacing = 2;
        TextStyle title;
        title.size = 28;
        title.weight = 700;
        TextStyle subtitle;
        subtitle.size = 13.5f;
        m_title = std::make_shared<Label>(L"Search", title);
        m_sub = std::make_shared<Label>(L"", subtitle, true);
        titles->add(m_title);
        titles->add(m_sub);
        head->titles = titles;
        head->add(titles);
        auto const play = std::make_shared<Button>(
            L"Play",
            [this] {
                if (!m_idx.empty()) Ctl().playIndices(m_idx, 0);
            },
            true);
        auto const shuffle = std::make_shared<Button>(
            L"Shuffle",
            [this] {
                if (!m_idx.empty()) Ctl().shuffleIndices(m_idx);
            },
            true);
        shuffle->setDice(true);
        shuffle->tooltip = L"Play a random song and keep shuffling";
        m_sort = std::make_shared<SearchSortButton>([this] { sortMenu(); }, false);
        m_sort->tooltip = L"Sort by";
        m_direction = std::make_shared<SearchSortButton>(
            [this] {
                m_asc = !m_asc;
                recompute();
            },
            true);
        m_direction->tooltip = L"Click to reverse the order";
        head->actions = {play, shuffle, m_sort, m_direction};
        for (auto const& action : head->actions)
            head->add(action);
        add(head);
        m_list = std::make_shared<TrackList>();
        m_list->a11y.name = L"Search results";
        add(m_list);
    }

    void setFilter(const std::wstring& query) override {
        auto const trimmed = vw::Trim(vw::Narrow(query));
        if (trimmed == m_query) return;
        m_query = trimmed;
        m_tokens.clear();
        for (auto const& token : vw::Split(vw::Lower(m_query), ' '))
            if (!token.empty()) m_tokens.push_back(token);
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
    static int score(const vw::Track& track, const std::string& query) {
        auto const title = vw::Lower(track.title);
        if (title == query) return 5;
        if (title.starts_with(query)) return 4;
        if (title.find(query) != std::string::npos) return 3;
        if (vw::Lower(track.artist).find(query) != std::string::npos ||
            vw::Lower(track.album).find(query) != std::string::npos)
            return 2;
        return 1;
    }
    void sortMenu() {
        std::vector<MenuItem> items;
        for (TrackSort const key : {TrackSort::Title, TrackSort::Artist, TrackSort::Album, TrackSort::DateAdded,
                                    TrackSort::Duration, TrackSort::Year}) {
            MenuItem item;
            item.label = TrackSortName(key);
            item.glyph = SortGlyph(item.label.c_str());
            item.systemIcon = true;
            item.checked = key == m_key;
            item.onClick = [this, key] {
                m_key = key;
                recompute();
            };
            items.push_back(item);
        }
        ShowMenu(items, m_sort->toWindow(Point{.x = 0, .y = m_sort->bounds().h + 4}));
    }
    void recompute() {
        auto const& c = Ctl();
        std::vector<int> found;
        if (c.snap && !m_tokens.empty()) {
            for (size_t i = 0; i < c.snap->tracks.size(); ++i) {
                auto const& blob = c.snap->tracks[i].searchBlob;
                if (std::ranges::all_of(m_tokens,
                                        [&blob](auto const& token) { return blob.find(token) != std::string::npos; }))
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
        m_list->setIndices(m_idx);
        m_list->visible = !m_idx.empty();
        if (m_empty) remove(m_empty.get());
        m_empty.reset();
        if (m_idx.empty()) {
            m_empty = std::make_shared<SearchEmpty>(Wide(m_query));
            add(m_empty);
        }
        m_title->setText(L"Results for \"" + Wide(m_query) + L"\"");
        m_sub->setText(Wide(std::to_string(m_idx.size()) + (m_idx.size() == 1 ? " song" : " songs")));
        m_sort->setLabel(L"\u2003 " + std::wstring(TrackSortName(m_key)) + L" \u2003");
        m_sort->a11y.name = TrackSortName(m_key);
        std::wstring order;
        if (m_key == TrackSort::Duration)
            order = m_asc ? L"Shortest first" : L"Longest first";
        else if (m_key == TrackSort::DateAdded || m_key == TrackSort::Year)
            order = m_asc ? L"Oldest first" : L"Newest first";
        else
            order = m_asc ? L"A to Z" : L"Z to A";
        m_direction->setLabel((m_asc ? L"\u2191 " : L"\u2193 ") + order);
        m_seenLib = c.libSerial;
        invalidateLayout();
        UiaStructureChanged();
    }

    std::shared_ptr<Label> m_title, m_sub;
    std::shared_ptr<Button> m_sort, m_direction;
    std::shared_ptr<TrackList> m_list;
    std::shared_ptr<Widget> m_empty;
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
