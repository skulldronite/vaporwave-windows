// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SearchHistory.h"
#include "ui/ShellInternal.h"
#include "util/Text.h"
#include "util/I18n.h"

namespace cr {
namespace {

class SearchInput : public TextInput {
 public:
  SearchInput() : TextInput(Tr(L"Search songs, artists or albums")) {
    trailingInset = 24;
    searchStyle = true;
  }
  void arrange(Rect r) override {
    TextInput::arrange(r);
    for (auto const& child : children())
      child->arrange(Rect{.x = r.w - 32, .y = (r.h - 28) / 2, .w = 28, .h = 28});
  }
  void paint(Painter& p) override {
    TextInput::paint(p);
    paintChildren(p);
  }
};

}  // namespace

void Shell::buildSearch(const std::shared_ptr<CaptionBar>& caption) {
  m_search = std::make_shared<SearchInput>();
  m_search->onChange = [this](const std::wstring&) {
    m_historyWanted = true;
    searchChanged();
  };
  m_search->onActivate = [this] { updateHistory(true); };
  m_search->onEscape = [this] { key(KeyEvent{.vk = VK_ESCAPE}); };
  m_search->onSubmit = [this](const std::wstring& text) {
    auto const query = vw::Trim(vw::Narrow(text));
    if (!query.empty()) {
      Ctl().user.addSearchHistory(query);
      Ctl().user.markDirty();
    }
    m_historyWanted = false;
    updateHistory();
  };
  auto const clear = std::make_shared<IconButton>(
      icon::Close, 11.0f, 28.0f, [this] { clearSearch(); }, false, L"Segoe Fluent Icons");
  clear->a11y.name = Tr(L"Clear search");
  clear->tooltip = Tr(L"Clear search");
  m_search->add(clear);
  caption->setCenter(m_search);
  m_back = std::make_shared<IconButton>(
      icon::Back, 15.0f, 30.0f, [this] { back(); }, false, L"Segoe Fluent Icons");
  m_back->setPointsWithWindow();
  m_back->a11y.name = Tr(L"Back");
  m_back->tooltip = Tr(L"Back");
  m_back->visible = false;
  caption->setBack(m_back);

  m_history = std::make_shared<SearchHistory>();
  m_search->focusPeer = m_history;
  m_history->onPick = [this](const std::string& query) {
    Ctl().user.addSearchHistory(query);
    m_historyWanted = false;
    m_search->setText(Wide(query));
    searchChanged();
    H()->setFocus(m_search.get());
    m_search->focusField();
    m_search->caretToEnd();
  };
  m_history->onRemove = [this](const std::string& query) {
    Ctl().user.removeSearchHistory(query);
    Ctl().user.markDirty();
    focusSearch();
  };
}

void Shell::searchChanged() {
  auto const query = vw::Trim(vw::Narrow(m_search->text()));
  if (query.empty()) {
    if (m_searching) {
      m_searching = false;
      show(m_stack.empty() ? page(m_dest) : m_stack.back().get());
    }
  } else {
    m_np->close();
    if (!m_searchPage) {
      m_searchPage = MakeSearchPage();
      m_searchPage->flex = 1;
      m_pageHost->add(m_searchPage);
    }
    m_searchPage->setFilter(Wide(query));
    if (!m_searching) {
      m_searching = true;
      show(m_searchPage.get());
    }
  }
  updateHistory();
}

void Shell::clearSearch() {
  m_historyWanted = false;
  m_search->setText(L"");
  searchChanged();
}

void Shell::focusSearch() {
  H()->setFocus(m_search.get());
  m_search->focusField();
  updateHistory(true);
}

void Shell::updateHistory(bool deliberate) {
  if (deliberate) m_historyWanted = true;
  bool const focused = H()->focus() == m_search.get();
  if (focused && m_np->openness() > 0.01f) {
    H()->setFocus(nullptr);
    m_historyWanted = false;
    m_history->setOpen(false);
    return;
  }
  if (!focused) m_historyWanted = false;
  bool const want = m_historyWanted && focused && vw::Trim(vw::Narrow(m_search->text())).empty() &&
                    !Ctl().user.searchHistory.empty() && m_np->openness() < 0.01f;
  if (want) m_history->refresh(Ctl().user.searchHistory);
  m_history->setOpen(want);
}

void Shell::updateNavigation() {
  static constexpr Dest order[] = {Dest::Tracks,  Dest::Albums,    Dest::Artists,
                                   Dest::Genres,  Dest::Playlists, Dest::Favourites,
                                   Dest::Effects, Dest::Settings};
  for (size_t i = 0; i < m_nav.size(); ++i)
    m_nav[i]->setSelected(!m_searching && order[i] == m_dest);
  bool const backVisible = m_searching || !m_stack.empty();
  if (m_back->visible != backVisible) {
    if (!backVisible && H()->focus() == m_back.get()) H()->setFocus(nullptr);
    m_back->visible = backVisible;
    Widget::invalidateLayout();
  }
}

}  // namespace cr
