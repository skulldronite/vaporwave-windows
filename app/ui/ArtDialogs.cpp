// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ArtDialogs.h"

#include "core/App.h"
#include "core/Pickers.h"
#include "gfx/Image.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/Panels.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <ranges>
#include <utility>

namespace cr {
using namespace art_detail;

namespace {

// ---- pick one of the playlist's songs
class ArtRow : public ClickPanel {
 public:
  ArtRow() {
    padding = Insets(8, 6);
    cross = Align::Center;
    spacing = 12;
    height = 56;
    m_img = std::make_shared<ImageView>(8.0f);
    m_img->width = 44;
    m_img->height = 44;
    m_img->placeholder = L"\xE00F";
    add(m_img);
    auto const t = std::make_shared<Stack>(true);
    t->flex = 1;
    t->cross = Align::Stretch;  // the labels are refilled without a layout pass: they must already
                                // span the row
    TextStyle a;
    a.size = 14;
    a.weight = 600;
    TextStyle b;
    b.size = 12.5f;
    m_title = std::make_shared<Label>(L"", a);
    m_sub = std::make_shared<Label>(L"", b, true);
    t->add(m_title);
    t->add(m_sub);
    add(t);
  }
  void setTrack(const vw::Track& tr) {
    m_artKey.reset();
    m_title->setTextNoLayout(Wide(tr.title));
    m_sub->setTextNoLayout(Wide(tr.artist));
    a11y.name = Wide(tr.title) + L", " + Wide(tr.artist);
    ItemData d;
    FillCover(d, tr, 96);
    m_img->noArt = d.imageKey.empty();
    m_img->setBitmap(nullptr);
    if (d.imageKey.empty()) return;
    std::weak_ptr<ImageView> const wk = m_img;
    std::string const key = d.imageKey;
    if (auto const b = H()->images().peek(key))
      m_img->setBitmap(b);
    else {
      m_artKey = std::make_shared<const std::string>(key);
      std::weak_ptr<const std::string> const request = m_artKey;
      H()->images().request(key, d.imageLoader, [wk, request] {
        if (auto const current = request.lock())
          if (auto const view = wk.lock()) view->setBitmap(H()->images().peek(*current));
      });
    }
  }

 private:
  std::shared_ptr<const std::string> m_artKey;
  std::shared_ptr<ImageView> m_img;
  std::shared_ptr<Label> m_title, m_sub;
};

void ShowSongPicker(uint64_t pid) {
  auto const* pl = Ctl().user.findPlaylist(pid);
  if ((pl == nullptr) || !Ctl().snap) return;
  auto const snapshot = Ctl().snap;
  auto available =
      pl->tracks | std::views::filter([&](vw::TrackId id) { return snapshot->indexOf(id) >= 0; });
  auto const songs =
      std::make_shared<const std::vector<vw::TrackId>>(available.begin(), available.end());
  if (songs->empty()) {
    H()->showToast(Tr(L"Add some songs first"));
    return;
  }
  auto const card = std::make_shared<ModalCard>(Tr(L"Pick a Song's Cover"), 480.0f);
  auto const items = std::make_shared<VirtualItems>();
  items->itemHeight = 56;
  items->gapY = 2;
  items->padding = Insets(0, 2, 0, 2);
  items->create = [] { return std::make_shared<ArtRow>(); };
  items->bind = [songs, snapshot, pid](Widget& w, int i) {
    if (i < 0 || std::cmp_greater_equal(i, songs->size())) return;
    int const index = snapshot->indexOf((*songs)[static_cast<size_t>(i)]);
    const vw::Track* t = index >= 0 ? &snapshot->tracks[static_cast<size_t>(index)] : nullptr;
    if (!t) return;
    auto& row = dynamic_cast<ArtRow&>(w);
    row.setTrack(*t);
    vw::TrackId const id = t->id;
    row.onClick = [pid, id] {
      H()->closePopups();
      auto const* current = Ctl().user.findPlaylist(pid);
      if (current == nullptr) return;
      if (std::ranges::find(current->tracks, id) == current->tracks.end()) {
        H()->showToast(Tr(L"That song is no longer in the playlist"));
        return;
      }
      if (!Ctl().snap || Ctl().snap->indexOf(id) < 0) {
        H()->showToast(Tr(L"That song is no longer in the library"));
        return;
      }
      Ctl().user.setPlaylistCover(pid, id);
      Ctl().notifyUserChanged();
    };
  };
  items->setCount(static_cast<int>(songs->size()));
  auto const scroll = std::make_shared<ScrollView>();
  scroll->setContent(items);
  scroll->height = 360;
  card->add(scroll);
  card->add(
      ButtonRow({std::make_shared<Button>(Tr(L"Cancel"), [] { H()->closePopups(); }, false)}));
  H()->showPopup(card, Point{.x = -1, .y = -1}, true);
}

}  // namespace

void ShowPlaylistArtworkMenu(uint64_t pid, Point at) {
  auto const* playlist = Ctl().user.findPlaylist(pid);
  if (playlist == nullptr) return;
  std::vector<MenuItem> items = {{.label = Tr(L"Choose from the songs in this playlist"),
                                  .glyph = icon::Music,
                                  .shortcut = L"",
                                  .onClick = [pid] { ShowSongPicker(pid); },
                                  .systemIcon = true,
                                  .children = {}},
                                 {.label = Tr(L"Choose an image..."),
                                  .glyph = icon::File,
                                  .shortcut = L"",
                                  .onClick =
                                      [pid] {
                                        auto const files =
                                            PickPaths(H()->hwnd(), false, false, true);
                                        if (!files.empty()) ShowCropper(pid, files.front());
                                      },
                                  .systemIcon = true,
                                  .children = {}}};
  if (!playlist->customArt.empty() || playlist->coverTrack != 0)
    items.push_back({.label = Tr(L"Remove Artwork"),
                     .glyph = icon::Delete,
                     .shortcut = L"",
                     .onClick =
                         [pid] {
                           if (Ctl().user.findPlaylist(pid) == nullptr) return;
                           Ctl().user.clearPlaylistArt(pid);
                           Ctl().notifyUserChanged();
                         },
                     .systemIcon = true,
                     .children = {}});
  ShowMenu(items, at);
}

void ShowPlaylistArtwork(uint64_t pid) {
  ShowPlaylistArtworkMenu(pid, Point{.x = -1, .y = -1});
}

}  // namespace cr
