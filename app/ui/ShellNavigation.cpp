#include "ui/ShellInternal.h"
#include "util/Log.h"

namespace cr {

Page* Shell::page(Dest d) {
    auto const it = m_pages.find(d);
    if (it != m_pages.end()) return it->second.get();
    double const started = NowMs();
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
    vw::Log("page constructed: {} in {:.3f} ms", static_cast<int>(d), NowMs() - started);
    return p.get();
}

void Shell::show(Page* next) {
    for (auto const& kv : m_pages)
        kv.second->visible = kv.second.get() == next;
    for (auto const& s : m_stack)
        s->visible = s.get() == next;
    if (m_searchPage) m_searchPage->visible = m_searchPage.get() == next;
    m_current = next;
    updateNavigation();
    next->shown();
    m_fade.set(0);
    m_fade.animateTo(1, 180);
    Widget::invalidateLayout();
    UiaStructureChanged();
}

void Shell::openDetail(const Detail& d) {
    if (m_searching) clearSearch();
    m_historyWanted = false;
    updateHistory();
    m_np->close();
    auto const p = MakeDetailPage(d, [] { GoBack(); });
    p->flex = 1;
    m_stack.push_back(p);
    m_pageHost->add(p);
    show(p.get());
}

void Shell::back() {
    if (m_searching) {
        clearSearch();
        return;
    }
    if (m_stack.empty()) return;
    m_dead.push_back(m_stack.back());
    m_pageHost->remove(m_stack.back().get());
    m_stack.pop_back();
    show(m_stack.empty() ? page(m_dest) : m_stack.back().get());
}

void Shell::navigate(Dest d) {
    if (m_searching) clearSearch();
    m_historyWanted = false;
    updateHistory();
    m_np->close();
    if ((m_current != nullptr) && d == m_dest && m_stack.empty()) return;  // already there: nothing to reload
    for (auto const& s : m_stack) {
        m_dead.push_back(s);
        m_pageHost->remove(s.get());
    }
    m_stack.clear();
    Page* next = page(d);
    for (auto const& kv : m_pages)
        kv.second->visible = kv.second.get() == next;
    m_dest = d;
    m_current = next;
    updateNavigation();
    next->shown();
    m_fade.set(0);
    m_fade.animateTo(1, 180);
    Widget::invalidateLayout();
}

void Shell::tick(double dt) {
    m_dead.clear();
    Ctl().tick(dt);
    if (m_bar) m_bar->tick();
    if (m_np) m_np->tick();
    if (m_current != nullptr) m_current->tick();
    updateHistory();
}

bool Shell::key(const KeyEvent& e) {
    auto& c = Ctl();
    if (e.vk == VK_ESCAPE) {
        if (m_np && m_np->openness() > 0.01f) {
            m_np->close();
            return true;
        }
        if (m_search && (!m_search->text().empty() || H()->focus() == m_search.get())) {
            clearSearch();
            H()->setFocus(nullptr);
            return true;
        }
        return false;
    }
    if (e.vk == VK_BROWSER_BACK || (e.alt && e.vk == VK_LEFT) ||
        (e.vk == VK_BACK && (m_searching || !m_stack.empty()))) {
        back();
        return true;
    }
    if (e.ctrl && !e.alt) {
        if (e.vk == 'F') {
            focusSearch();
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
        focusSearch();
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
    default:
        return false;
    }
}

}  // namespace cr
