// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Shell.h"

#include "core/App.h"
#include "core/Pickers.h"
#include "util/Text.h"
#include "ui/Automation.h"
#include "ui/ExportProgressStrip.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/NowPlaying.h"
#include "ui/SearchHistory.h"
#include "ui/ShellInternal.h"
#include "ui/TextInput.h"
#include "ui/VisualizerTuning.h"
#include "util/I18n.h"

namespace cr {

// the shell
namespace {
Shell*& CurrentShell() {
  static Shell* shell = nullptr;
  return shell;
}
}  // namespace
void OpenDetail(const Detail& d) {
  if (CurrentShell() != nullptr) CurrentShell()->openDetail(d);
}
void OpenLicenses() {
  if (CurrentShell() != nullptr) CurrentShell()->openLicenses();
}
void GoBack() {
  if (CurrentShell() != nullptr) CurrentShell()->back();
}

// the main stack with the full-screen player on top of it (below the title bar)
namespace {
class Overlay : public Widget {
 public:
  std::shared_ptr<TextInput> search;
  // The full-screen player is opaque and covers everything below the title bar, so while it is
  // fully open the page area and the player bar underneath are not painted at all.
  NowPlayingView* player = nullptr;
  Widget *body = nullptr, *bar = nullptr, *exportStrip = nullptr;
  void paint(Painter& p) override {
    bool const covered = player != nullptr && player->visible && player->openness() >= 0.999f;
    if (body != nullptr) body->occluded = covered;
    if (bar != nullptr) bar->occluded = covered;
    paintChildren(p);
  }
  Size measure(Size avail) override { return avail; }
  void arrange(Rect r) override {
    m_bounds = r;
    if (!m_kids.empty()) m_kids[0]->arrange(Rect{.x = 0, .y = 0, .w = r.w, .h = r.h});
    if (m_kids.size() > 1)
      m_kids[1]->arrange(Rect{.x = 0,
                              .y = CaptionBar::kHeight,
                              .w = r.w,
                              .h = std::max(0.0f, r.h - CaptionBar::kHeight)});
    if (exportStrip && exportStrip->visible) {
      Point const at = search->toWindow(Point{.x = 0, .y = search->bounds().h + 6});
      exportStrip->arrange({.x = at.x, .y = at.y, .w = search->bounds().w, .h = 52});
    }
    if (m_kids.size() > 3 && m_kids[3]->visible) {
      Size const size = m_kids[3]->desired(Size{.w = search->bounds().w, .h = r.h - 48});
      Point const at = search->toWindow(Point{.x = 0, .y = search->bounds().h + 6});
      m_kids[3]->arrange(Rect{.x = at.x, .y = at.y + (exportStrip && exportStrip->visible ? 58 : 0),
                               .w = search->bounds().w, .h = size.h});
    }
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
  buildSearch(caption);
  root->add(caption);

  // sidebar
  auto side = std::make_shared<Stack>(true);
  side->width = 232;
  side->padding = Insets(12, 8, 8, 12);
  side->spacing = 2;
  side->cross = Align::Stretch;
  side->a11y.role = Role::Pane;
  side->a11y.name = Tr(L"Navigation");
  TextStyle sec;
  sec.size = 11.5f;
  sec.weight = 700;
  sec.trim = false;
  auto const libLabel = std::make_shared<Label>(Tr(L"LIBRARY"), sec, true);
  libLabel->margin = Insets(16, 8, 0, 8);
  side->add(libLabel);
  struct Item {
    Dest d;
    const wchar_t* glyph;
    std::wstring name;
  };
  const Item top[] = {{.d = Dest::Tracks, .glyph = icon::Music, .name = Tr(L"Tracks")},
                      {.d = Dest::Albums, .glyph = icon::Album, .name = Tr(L"Albums")},
                      {.d = Dest::Artists, .glyph = icon::Artist, .name = Tr(L"Artists")},
                      {.d = Dest::Genres, .glyph = icon::Genre, .name = Tr(L"Genres")},
                      {.d = Dest::Playlists, .glyph = icon::Playlist, .name = Tr(L"Playlists")},
                      {.d = Dest::Favourites, .glyph = icon::Heart, .name = Tr(L"Favourites")}};
  const Item bottom[] = {{.d = Dest::Effects, .glyph = icon::Bolt, .name = Tr(L"FX Studio")},
                         {.d = Dest::Settings, .glyph = icon::Settings, .name = Tr(L"Settings")}};
  auto const addNav = [&](const Item& it) {
    Dest const d = it.d;
    auto const b = std::make_shared<NavButton>(it.glyph, it.name, [this, d] { navigate(d); });
    m_nav.push_back(b);
    side->add(b);
  };
  for (const auto& it : top)
    addNav(it);
  auto const tuner = MakeVisualizerTuningPanel();
  tuner->visible = false;
  tuner->flex = 1;
  side->add(tuner);
  side->add(std::make_shared<Spacer>(0.0f, 0.0f, 1.0f));
  for (const auto& it : bottom) addNav(it);
  auto const mid = std::make_shared<ShellBody>(side, libLabel, tuner, [this] {
    if (m_dest != Dest::Effects || !m_stack.empty() || m_searching
        || !Ctl().user.settings.visualizer.enabled) return 0;
    if (Ctl().user.settings.fxVisualizerExpanded) return ExpandedVisualizerTuningOpen() ? 1 : 0;
    return PreviewVisualizerTuningOpen() ? 2 : 0;
  }, [this] { return m_dest == Dest::Effects && m_stack.empty() && !m_searching; });

  // page area
  m_pageHost = std::make_shared<PageHost>(this);
  m_pageHost->flex = 1;
  m_pageHost->margin = Insets(0, 4, 12, 12);
  mid->add(m_pageHost);
  root->add(mid);

  m_bar = std::make_shared<PlayerBar>();
  root->add(m_bar);

  m_np = std::make_shared<NowPlayingView>();
  m_np->onVisibilityChanged = [body = std::weak_ptr<Widget>(mid),
                               bar = std::weak_ptr<Widget>(m_bar)](bool shown) {
    if (auto const widget = body.lock()) widget->a11y.exposed = !shown;
    if (auto const widget = bar.lock()) widget->a11y.exposed = !shown;
  };
  m_np->onOpenEffects = [this] { navigate(Dest::Effects); };
  m_bar->onOpenEffects = [this] { navigate(Dest::Effects); };
  m_bar->onExpand = [this] { m_np->open(); };
  m_bar->onOpenPanel = [this](int tab) { m_np->openPanel(tab); };
  m_bar->onDragBegin = [this] { m_np->beginDrag(); };
  m_bar->onDragBy = [this](float dy) { m_np->dragTo(dy / std::max(100.0f, m_np->bounds().h)); };
  m_bar->onDragEnd = [this](float v) { m_np->endDrag(v); };
  auto const ov = std::make_shared<Overlay>();
  ov->add(root);
  ov->add(m_np);
  ov->player = m_np.get();
  ov->body = mid.get();
  ov->bar = m_bar.get();
  ov->search = m_search;
  auto exportStrip = MakeExportProgressStrip();
  ov->add(exportStrip);
  ov->exportStrip = exportStrip.get();
  ov->add(m_history);
  m_root = ov;
  navigate(Dest::Tracks);
}

}  // namespace cr

namespace cr {
void Shell::openAudioFiles() {
  auto const files = PickPaths(m_win.hwnd(), false, true);
  std::vector<std::string> paths;
  paths.reserve(files.size());
  for (auto const& file : files) paths.push_back(vw::Narrow(file));
  if (!paths.empty()) Ctl().openPaths(paths);
}
}  // namespace cr
