#include "ui/Shell.h"

#include "core/App.h"
#include "ui/Automation.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/NowPlaying.h"
#include "ui/ShellInternal.h"
#include "ui/TextInput.h"

namespace cr {

// ------------------------------------------------------------------------------------------------ a navigation row
// ------------------------------------------------------------------------------------------------ placeholder page
namespace {
class PlaceholderPage : public Page {
public:
    PlaceholderPage(const std::wstring& title, const std::wstring& note) {
        padding = Insets(28, 24);
        spacing = 8;
        TextStyle t;
        t.size = 28;
        t.weight = 700;
        t.trim = false;
        TextStyle s;
        s.size = 14;
        s.trim = false;
        add(std::make_shared<Label>(title, t));
        add(std::make_shared<Label>(note, s, true));
        a11y.name = title;
    }
};
}  // namespace
std::shared_ptr<Page> MakePlaceholderPage(const std::wstring& title, const std::wstring& note) {
    return std::make_shared<PlaceholderPage>(title, note);
}

// ------------------------------------------------------------------------------------------------ the shell
namespace {
Shell*& CurrentShell() {
    static Shell* shell = nullptr;
    return shell;
}
}  // namespace
void OpenDetail(const Detail& d) {
    if (CurrentShell() != nullptr) CurrentShell()->openDetail(d);
}
void GoBack() {
    if (CurrentShell() != nullptr) CurrentShell()->back();
}

// the main stack with the full-screen player on top of it (below the title bar)
namespace {
class Overlay : public Widget {
public:
    Size measure(Size avail) override { return avail; }
    void arrange(Rect r) override {
        m_bounds = r;
        if (!m_kids.empty()) m_kids[0]->arrange(Rect{.x = 0, .y = 0, .w = r.w, .h = r.h});
        if (m_kids.size() > 1)
            m_kids[1]->arrange(
                Rect{.x = 0, .y = CaptionBar::kHeight, .w = r.w, .h = std::max(0.0f, r.h - CaptionBar::kHeight)});
    }
};

}  // namespace

Shell::Shell(Window& w) : m_win(w) {
    CurrentShell() = this;
    auto const root = std::make_shared<Stack>(true);
    root->cross = Align::Stretch;
    root->a11y.role = Role::Window;
    root->a11y.name = L"Vaporwave";

    auto const caption = std::make_shared<CaptionBar>(L"");
    m_search = std::make_shared<TextInput>(L"Search songs, artists or albums");
    m_search->a11y.name = L"Search";
    m_search->onChange = [this](const std::wstring& q) {
        // searching from a detail page or a page without lists goes to the songs page first
        if (!q.empty() &&
            (!m_stack.empty() || m_dest == Dest::Effects || m_dest == Dest::Files || m_dest == Dest::Settings))
            navigate(Dest::Tracks);
        if (m_current) m_current->setFilter(q);
    };
    m_search->onEscape = [this] {
        m_search->setText(L"");
        if (m_current) m_current->setFilter(L"");
        H()->setFocus(nullptr);
    };
    caption->setCenter(m_search);
    root->add(caption);

    auto const mid = std::make_shared<Stack>(false);
    mid->flex = 1;
    mid->cross = Align::Stretch;

    // sidebar
    auto side = std::make_shared<Stack>(true);
    side->width = 232;
    side->padding = Insets(12, 8, 8, 12);
    side->spacing = 2;
    side->cross = Align::Stretch;
    side->a11y.role = Role::Pane;
    side->a11y.name = L"Navigation";
    TextStyle sec;
    sec.size = 11.5f;
    sec.weight = 700;
    sec.trim = false;
    auto const libLabel = std::make_shared<Label>(L"LIBRARY", sec, true);
    libLabel->margin = Insets(16, 8, 0, 8);
    side->add(libLabel);
    struct Item {
        Dest d;
        const wchar_t* glyph;
        const wchar_t* name;
    };
    const Item top[] = {{.d = Dest::Tracks, .glyph = icon::Music, .name = L"Tracks"},
                        {.d = Dest::Albums, .glyph = icon::Album, .name = L"Albums"},
                        {.d = Dest::Artists, .glyph = icon::Artist, .name = L"Artists"},
                        {.d = Dest::Genres, .glyph = icon::Genre, .name = L"Genres"},
                        {.d = Dest::Playlists, .glyph = icon::Playlist, .name = L"Playlists"},
                        {.d = Dest::Favourites, .glyph = icon::Heart, .name = L"Favourites"}};
    const Item bottom[] = {{.d = Dest::Effects, .glyph = icon::Equalizer, .name = L"FX Studio"},
                           {.d = Dest::Files, .glyph = icon::File, .name = L"Files"},
                           {.d = Dest::Settings, .glyph = icon::Settings, .name = L"Settings"}};
    auto const addNav = [&](const Item& it) {
        Dest const d = it.d;
        auto const b = std::make_shared<NavButton>(it.glyph, it.name, [this, d] { navigate(d); });
        m_nav.push_back(b);
        side->add(b);
    };
    for (const auto& it : top)
        addNav(it);
    side->add(std::make_shared<Spacer>(0.0f, 0.0f, 1.0f));
    for (const auto& it : bottom)
        addNav(it);
    mid->add(side);

    // page area
    m_pageHost = std::make_shared<PageHost>(this);
    m_pageHost->flex = 1;
    m_pageHost->margin = Insets(0, 4, 12, 12);
    mid->add(m_pageHost);
    root->add(mid);

    m_bar = std::make_shared<PlayerBar>();
    root->add(m_bar);

    m_np = std::make_shared<NowPlayingView>();
    m_bar->onExpand = [this] { m_np->open(); };
    m_bar->onOpenPanel = [this](int tab) { m_np->openPanel(tab); };
    m_bar->onDragBegin = [this] { m_np->beginDrag(); };
    m_bar->onDragBy = [this](float dy) { m_np->dragTo(dy / std::max(100.0f, m_np->bounds().h)); };
    m_bar->onDragEnd = [this](float v) { m_np->endDrag(v); };
    auto const ov = std::make_shared<Overlay>();
    ov->add(root);
    ov->add(m_np);
    m_root = ov;
    navigate(Dest::Tracks);
}

}  // namespace cr
