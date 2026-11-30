#include "ui/Shell.h"

#include "core/App.h"
#include "ui/Automation.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/NowPlaying.h"
#include "ui/TextInput.h"

namespace cr {

// ------------------------------------------------------------------------------------------------ a navigation row
class NavButton : public Widget {
public:
    NavButton(std::wstring glyph, std::wstring label, std::function<void()> onClick)
        : m_glyph(std::move(glyph)), m_label(std::move(label)), onClick(std::move(onClick)) {
        focusable = true;
        height = 44;
        a11y.role = Role::Button;
        a11y.name = m_label;
    }
    Size measure(Size avail) override { return Size{avail.w, 44}; }
    void setSelected(bool on) {
        if (on != m_selected) {
            m_selected = on;
            m_sel.animateTo(on ? 1.0f : 0.0f, 160);
            invalidate();
        }
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect r = localBounds();
        float hv = m_hover.value(), sv = m_sel.value();
        Color tint = pal.dark ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1};
        p.fillRound(r, 14, WithAlpha(tint, 0.06f * hv * (1 - sv)));
        p.fillRound(r, 14, WithAlpha(pal.primary, pal.primarySoft.a * sv));
        if (m_kbFocus) p.strokeRound(r, 14, 2, pal.primary);
        TextStyle ic;
        ic.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
        ic.size = 17;
        ic.trim = false;
        auto g = p.text().layout(m_glyph, ic, 28, 28);
        p.drawText(g.Get(), Point{16, 12}, Mix(pal.textDim, pal.primary, sv));
        TextStyle ts;
        ts.size = 14.5f;
        ts.weight = 600;
        auto l = p.text().layout(m_label, ts, r.w - 64);
        DWRITE_TEXT_METRICS tm{};
        l->GetMetrics(&tm);
        p.drawText(l.Get(), Point{52, (r.h - tm.height) / 2}, Mix(pal.text, pal.primary, sv));
        // the accent bar on the left edge of the selected row
        if (sv > 0.01f) p.fillRound(Rect{0, r.h / 2 - 11 * sv, 3, 22 * sv}, 1.5f, pal.primary);
    }
    bool pointer(const PointerEvent& e) override {
        if (e.type == PointerEvent::Down && e.button == 1) {
            H()->setFocus(this);
            return true;
        }
        if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
            if (onClick) onClick();
            return true;
        }
        return false;
    }
    void hover(bool on) override {
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        H()->setCursor(on ? IDC_HAND : IDC_ARROW);
        invalidate();
    }
    bool key(const KeyEvent& e) override {
        if (e.vk == VK_RETURN || e.vk == VK_SPACE) {
            if (onClick) onClick();
            return true;
        }
        return false;
    }
    void focusChanged(bool f) override {
        m_kbFocus = f && H()->focusVisible();
        invalidate();
    }
    bool invokable() const override { return true; }
    void invoke() override {
        if (onClick) onClick();
    }
    std::function<void()> onClick;

private:
    std::wstring m_glyph, m_label;
    bool m_selected = false, m_kbFocus = false;
    AnimatedFloat m_hover{0}, m_sel{0};
};

// ------------------------------------------------------------------------------------------------ the page area
// a rounded panel; the visible page fades in when it changes
class PageHost : public Widget {
public:
    explicit PageHost(Shell* s) : m_shell(s) {
        a11y.role = Role::Pane;
        a11y.name = L"Content";
    }
    void paint(Painter& p) override {
        Rect r = localBounds();
        p.fillRound(r, 20, Pal().container);
        float a = m_shell->m_fade.value();
        p.pushClip(r);
        if (a < 0.999f) p.pushOpacity(a);
        paintChildren(p);
        if (a < 0.999f) p.popOpacity();
        p.popClip();
    }

private:
    Shell* m_shell;
};

// ------------------------------------------------------------------------------------------------ placeholder page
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
std::shared_ptr<Page> MakePlaceholderPage(const std::wstring& title, const std::wstring& note) {
    return std::make_shared<PlaceholderPage>(title, note);
}

// ------------------------------------------------------------------------------------------------ the shell
static Shell* g_shell = nullptr;
void OpenDetail(const Detail& d) {
    if (g_shell) g_shell->openDetail(d);
}
void GoBack() {
    if (g_shell) g_shell->back();
}

// the main stack with the full-screen player on top of it (below the title bar)
class Overlay : public Widget {
public:
    Size measure(Size avail) override { return avail; }
    void arrange(Rect r) override {
        m_bounds = r;
        if (m_kids.size() > 0) m_kids[0]->arrange(Rect{0, 0, r.w, r.h});
        if (m_kids.size() > 1)
            m_kids[1]->arrange(Rect{0, CaptionBar::kHeight, r.w, std::max(0.0f, r.h - CaptionBar::kHeight)});
    }
};

Shell::Shell(Window& w) : m_win(w) {
    g_shell = this;
    auto root = std::make_shared<Stack>(true);
    root->cross = Align::Stretch;
    root->a11y.role = Role::Window;
    root->a11y.name = L"Vaporwave";

    auto caption = std::make_shared<CaptionBar>(L"");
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

    auto mid = std::make_shared<Stack>(false);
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
    auto libLabel = std::make_shared<Label>(L"LIBRARY", sec, true);
    libLabel->margin = Insets(16, 8, 0, 8);
    side->add(libLabel);
    struct Item {
        Dest d;
        const wchar_t* glyph;
        const wchar_t* name;
    };
    const Item top[] = {
        {Dest::Tracks, icon::Music, L"Tracks"},          {Dest::Albums, icon::Album, L"Albums"},
        {Dest::Artists, icon::Artist, L"Artists"},       {Dest::Genres, icon::Genre, L"Genres"},
        {Dest::Playlists, icon::Playlist, L"Playlists"}, {Dest::Favourites, icon::Heart, L"Favourites"}};
    const Item bottom[] = {{Dest::Effects, icon::Equalizer, L"FX Studio"},
                           {Dest::Files, icon::File, L"Files"},
                           {Dest::Settings, icon::Settings, L"Settings"}};
    auto addNav = [&](const Item& it) {
        Dest d = it.d;
        auto b = std::make_shared<NavButton>(it.glyph, it.name, [this, d] { navigate(d); });
        m_nav.push_back(b);
        side->add(b);
    };
    for (auto& it : top)
        addNav(it);
    side->add(std::make_shared<Spacer>(0.0f, 0.0f, 1.0f));
    for (auto& it : bottom)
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
    auto ov = std::make_shared<Overlay>();
    ov->add(root);
    ov->add(m_np);
    m_root = ov;
    navigate(Dest::Tracks);
}

Page* Shell::page(Dest d) {
    auto it = m_pages.find(d);
    if (it != m_pages.end()) return it->second.get();
    std::shared_ptr<Page> p;
    switch (d) {
    case Dest::Tracks:
        p = MakeTracksPage(false);
        break;
    case Dest::Albums:
        p = MakeGroupsPage(0);
        break;
    case Dest::Artists:
        p = MakeGroupsPage(1);
        break;
    case Dest::Genres:
        p = MakeGroupsPage(2);
        break;
    case Dest::Playlists:
        p = MakeGroupsPage(3);
        break;
    case Dest::Favourites:
        p = MakeTracksPage(true);
        break;
    case Dest::Effects:
        p = MakeFxPage();
        break;
    case Dest::Files:
        p = MakeFilesPage();
        break;
    case Dest::Settings:
        p = MakeSettingsPage();
        break;
    }
    p->flex = 1;
    m_pages[d] = p;
    m_pageHost->add(p);
    return p.get();
}

void Shell::show(Page* next) {
    for (auto& kv : m_pages)
        kv.second->visible = kv.second.get() == next;
    for (auto& s : m_stack)
        s->visible = s.get() == next;
    m_current = next;
    next->shown();
    m_fade.set(0);
    m_fade.animateTo(1, 180);
    m_pageHost->invalidateLayout();
    UiaStructureChanged();
}

void Shell::openDetail(const Detail& d) {
    auto p = MakeDetailPage(d, [] { GoBack(); });
    p->flex = 1;
    m_stack.push_back(p);
    m_pageHost->add(p);
    show(p.get());
}

void Shell::back() {
    if (m_stack.empty()) return;
    m_dead.push_back(m_stack.back());
    m_pageHost->remove(m_stack.back().get());
    m_stack.pop_back();
    show(m_stack.empty() ? page(m_dest) : m_stack.back().get());
}

void Shell::navigate(Dest d) {
    if (m_current && d == m_dest && m_stack.empty()) return;  // already there: nothing to reload
    for (auto& s : m_stack) {
        m_dead.push_back(s);
        m_pageHost->remove(s.get());
    }
    m_stack.clear();
    Page* next = page(d);
    for (auto& kv : m_pages)
        kv.second->visible = kv.second.get() == next;
    m_dest = d;
    m_current = next;
    for (size_t i = 0; i < m_nav.size(); ++i) {
        static const Dest order[] = {Dest::Tracks,     Dest::Albums,  Dest::Artists, Dest::Genres,  Dest::Playlists,
                                     Dest::Favourites, Dest::Effects, Dest::Files,   Dest::Settings};
        m_nav[i]->setSelected(order[i] == d);
    }
    next->setFilter(m_search ? m_search->text() : L"");
    next->shown();
    m_fade.set(0);
    m_fade.animateTo(1, 180);
    m_pageHost->invalidateLayout();
}

void Shell::tick(double dt) {
    m_dead.clear();
    Ctl().tick(dt);
    if (m_bar) m_bar->tick();
    if (m_np) m_np->tick();
    if (m_current) m_current->tick();
}

bool Shell::key(const KeyEvent& e) {
    auto& c = Ctl();
    if (m_np && m_np->openness() > 0.01f) {
        if (e.vk == VK_ESCAPE) {
            m_np->close();
            return true;
        }
    }
    if (e.vk == VK_BROWSER_BACK || (e.alt && e.vk == VK_LEFT) || (e.vk == VK_BACK && !m_stack.empty())) {
        back();
        return true;
    }
    if (e.ctrl && !e.alt) {
        if (e.vk == 'F') {
            m_search->focusField();
            return true;
        }
        if (e.vk == VK_RIGHT) {
            c.nextTrack();
            return true;
        }
        if (e.vk == VK_LEFT) {
            c.prevTrack();
            return true;
        }
    }
    if (e.ctrl || e.alt) return false;
    switch (e.vk) {
    case VK_OEM_2:
        m_search->focusField();
        return true;  // "/"
    case VK_UP:
        c.setVolume(std::min(1.0f, c.audio.volume() + 0.05f));
        return true;
    case VK_DOWN:
        c.setVolume(std::max(0.0f, c.audio.volume() - 0.05f));
        return true;
    case VK_SPACE:
        c.togglePlay();
        return true;
    case VK_LEFT:
        c.seekRelative(-5);
        return true;
    case VK_RIGHT:
        c.seekRelative(5);
        return true;
    case 'N':
        c.nextTrack();
        return true;
    case 'P':
        c.prevTrack();
        return true;
    case 'M':
        c.setMuted(!c.muted());
        return true;
    case 'S':
        c.setShuffle(!c.queue.shuffle());
        return true;
    case 'R':
        c.cycleRepeat();
        return true;
    }
    return false;
}

}  // namespace cr
