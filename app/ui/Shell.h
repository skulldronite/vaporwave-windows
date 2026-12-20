// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
// The application frame: title bar with the search box, the navigation sidebar, the page area and
// the player bar.
#include "ui/PlayerBar.h"
#include "ui/Widget.h"
#include "ui/Window.h"

#include <map>

namespace cr {

enum class Dest : std::uint8_t {
  Tracks,
  Albums,
  Artists,
  Genres,
  Playlists,
  Favourites,
  Effects,
  Settings
};

// One library group, playlist or spotlight opened from its overview.
struct Detail {
  enum class Kind : std::uint8_t { Album, Artist, Genre, Playlist, Spotlight };
  using enum Kind;
  Kind kind = Album;
  std::string key;  // album key, artist name or genre name
  uint64_t id = 0;  // playlist id or SpotlightKind value
};

// something shown in the page area
class Page : public Stack {
 public:
  Page() : Stack(true) {
    a11y.role = Role::Pane;
    cross = Align::Stretch;
  }
  virtual void tick() {}  // called about 30 times a second while the page is visible
  virtual void shown() {}
  virtual void setFilter(const std::wstring&) {}  // the search box text
};

std::shared_ptr<Page> MakeSearchPage();
std::shared_ptr<Page> MakeTracksPage(bool favourites);
std::shared_ptr<Page> MakeGroupsPage(int kind);  // 0 albums, 1 artists, 2 genres, 3 playlists
std::shared_ptr<Page> MakeDetailPage(const Detail& d, std::function<void()> back);
void OpenDetail(const Detail& d);
void GoBack();
void OpenLicenses();
std::shared_ptr<Page> MakeLicensesPage(std::function<void()> back);
std::shared_ptr<Page> MakeSettingsPage();
std::shared_ptr<Page> MakeFxPage();

class Shell {
 public:
  explicit Shell(Window& w);
  [[nodiscard]] std::shared_ptr<Widget> root() const { return m_root; }
  void tick(double dt);
  bool key(const KeyEvent& e);
  void controllerCommand(PadAction action);
  void navigate(Dest d);
  void openDetail(const Detail& d);
  void openLicenses();
  void back();

 private:
  Page* page(Dest d);
  void buildSearch(const std::shared_ptr<class CaptionBar>& caption);
  void searchChanged();
  void clearSearch();
  void focusSearch();
  void openAudioFiles();
  void updateHistory(bool deliberate = false);
  void updateNavigation();
  Window& m_win;
  std::shared_ptr<Widget> m_root;
  std::shared_ptr<class NowPlayingView> m_np;
  std::shared_ptr<Widget> m_pageHost;
  std::shared_ptr<PlayerBar> m_bar;
  std::vector<std::shared_ptr<class NavButton>> m_nav;
  std::map<Dest, std::shared_ptr<Page>> m_pages;
  std::vector<std::shared_ptr<Page>>
      m_stack;  // detail pages opened on top of the current destination
  std::vector<std::shared_ptr<Page>>
      m_dead;  // closed pages, freed on the next tick (a page's own button may have closed it)
  void show(Page* next);
  void beginTransition(Page* next);
  void pushPage(const std::shared_ptr<Page>& page);  // on top of the current destination
  Dest m_dest = Dest::Tracks;
  Page* m_current = nullptr;
  std::shared_ptr<class TextInput> m_search;
  std::shared_ptr<class SearchHistory> m_history;
  std::shared_ptr<IconButton> m_back;
  std::shared_ptr<Page> m_searchPage;
  bool m_searching = false, m_historyWanted = false;
  AnimatedFloat m_transition{1};
  std::shared_ptr<Page> m_transitionFrom;
  bool m_outgoing = false;
  friend class PageHost;
};

}  // namespace cr
