// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ExportProgressStrip.h"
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

void Shell::beginTransition(const Page* next) {
  if (m_transition.value() * (m_outgoing ? 350.0f : 260.0f) >= 90.0f) m_transitionFrom.reset();
  // Retain an outgoing detail even if navigation has already removed its parent.
  if (!m_transitionFrom && (m_current != nullptr) && m_current != next)
    m_transitionFrom = std::static_pointer_cast<Page>(m_current->shared_from_this());
  m_outgoing = m_transitionFrom != nullptr;
  m_transition.set(0);
  m_transition.animateTo(1, m_outgoing ? 350.0f : 260.0f, EaseLinear);
}

void Shell::show(Page* next) {
  beginTransition(next);
  for (auto const& kv : m_pages)
    kv.second->visible = kv.second.get() == next;
  for (auto const& s : m_stack)
    s->visible = s.get() == next;
  if (m_searchPage) m_searchPage->visible = m_searchPage.get() == next;
  m_current = next;
  updateNavigation();
  next->shown();
  Widget::invalidateLayout();
  UiaStructureChanged();
}

void Shell::pushPage(const std::shared_ptr<Page>& next) {
  if (m_searching) clearSearch();
  m_historyWanted = false;
  updateHistory();
  m_np->close();
  next->flex = 1;
  m_stack.push_back(next);
  m_pageHost->add(next);
  show(next.get());
}

void Shell::openDetail(const Detail& d) {
  pushPage(MakeDetailPage(d, [] { GoBack(); }));
}

void Shell::openLicenses() {
  pushPage(MakeLicensesPage([] { GoBack(); }));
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
  if ((m_current != nullptr) && d == m_dest && m_stack.empty())
    return;  // already there: nothing to reload
  for (auto const& s : m_stack) {
    m_dead.push_back(s);
    m_pageHost->remove(s.get());
  }
  m_stack.clear();
  Page* next = page(d);
  beginTransition(next);
  for (auto const& kv : m_pages)
    kv.second->visible = kv.second.get() == next;
  m_dest = d;
  m_current = next;
  updateNavigation();
  next->shown();
  Widget::invalidateLayout();
}

void Shell::tick(double dt) {
  if (m_transition.value() >= 1) m_transitionFrom.reset();
  m_dead.clear();
  Ctl().tick(dt);
  TickBackgroundExports();
  if (m_bar) m_bar->tick();
  if (m_np) m_np->tick();
  if (m_current != nullptr) m_current->tick();
  updateHistory();
}

}  // namespace cr
