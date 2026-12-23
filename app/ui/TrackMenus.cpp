// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/Icons.h"
#include "ui/MatIcons.h"
#include "ui/Shell.h"
#include "ui/TrackActions.h"
#include "ui/TrackDetails.h"
#include "ui/TrackList.h"
#include "util/I18n.h"
#include "util/Text.h"

namespace cr {

// menus
namespace {
std::vector<MenuItem> PlaylistItems(vw::TrackId id) {
  std::vector<MenuItem> items;
  for (auto const& playlist : Ctl().user.playlists) {
    uint64_t const pid = playlist.id;
    std::wstring const name = Wide(playlist.name);
    items.push_back({.label = name,
                     .glyph = icon::Playlist,
                     .shortcut = L"",
                     .onClick =
                         [pid, id, name = name] {
                           if (Ctl().user.findPlaylist(pid) == nullptr) {
                             H()->showToast(Tr(L"This playlist no longer exists"));
                             return;
                           }
                           if (Ctl().user.addToPlaylist(pid, id)) {
                             Ctl().notifyUserChanged();
                             H()->showToast(Fmt(L"Added to {}", name));
                           } else
                             H()->showToast(Fmt(L"Already in {}", name));
                         },
                     .systemIcon = true,
                     .children = {}});
  }
  if (!items.empty()) {
    MenuItem separator;
    separator.separator = true;
    items.push_back(separator);
  }
  items.push_back({.label = Tr(L"New Playlist..."),
                   .glyph = icon::Add,
                   .shortcut = L"",
                   .onClick =
                       [id] {
                         ShowTextDialog(
                             Tr(L"New Playlist"), Tr(L"Playlist Name"), L"", Tr(L"Create"),
                             [id](const std::wstring& name) {
                               std::string const n = vw::Narrow(name);
                               if (Ctl().user.playlistNameTaken(n)) {
                                 H()->showToast(Tr(L"A playlist with that name already exists"));
                                 return;
                               }
                               uint64_t const pid = Ctl().user.createPlaylist(n);
                               Ctl().user.addToPlaylist(pid, id);
                               Ctl().notifyUserChanged();
                               H()->showToast(Fmt(L"Created \"{}\"", name));
                             });
                       },
                   .systemIcon = true,
                   .children = {}});
  return items;
}
}  // namespace

void ShowAddToPlaylistMenu(vw::TrackId id, Point at) {
  ShowMenu(PlaylistItems(id), at);
}

void ShowTrackMenu(vw::TrackId id, Point at, uint64_t playlistId,
                   std::optional<size_t> playlistPosition, bool hideGoTo) {
  std::vector<MenuItem> items;
  items.push_back({.label = Tr(L"Play Next"),
                   .glyph = mat::SkipNext,
                   .shortcut = L"",
                   .onClick =
                       [id] {
                         Ctl().queueTrack(id, true);
                         H()->showToast(Tr(L"Playing next"));
                       },
                   .children = {}});
  items.push_back({.label = Tr(L"Add to Queue"),
                   .glyph = mat::QueueMusic,
                   .shortcut = L"",
                   .onClick =
                       [id] {
                         Ctl().queueTrack(id, false);
                         H()->showToast(Tr(L"Added to the queue"));
                       },
                   .children = {}});
  items.push_back({.label = Tr(L"Add to Playlist"),
                   .glyph = icon::PlaylistAdd,
                   .shortcut = L"",
                   .onClick = {},
                   .systemIcon = true,
                   .children = PlaylistItems(id)});
  bool const fav = Ctl().user.isFavourite(id);
  items.push_back({.label = fav ? Tr(L"Remove from Favourites") : Tr(L"Add to Favourites"),
                   .glyph = fav ? mat::Favorite : mat::FavoriteBorder,
                   .shortcut = L"",
                   .onClick = [id] { Ctl().toggleFavourite(id); },
                   .children = {}});
  if (playlistId != 0u && playlistPosition) {
    MenuItem sep;
    sep.separator = true;
    items.push_back(sep);
    items.push_back({.label = Tr(L"Remove from This Playlist"),
                     .glyph = icon::Delete,
                     .shortcut = L"",
                     .onClick =
                         [id, playlistId, position = *playlistPosition] {
                           auto const* pl = Ctl().user.findPlaylist(playlistId);
                           if (pl == nullptr || position >= pl->tracks.size() ||
                               pl->tracks[position] != id)
                             return;
                           Ctl().user.removeFromPlaylist(playlistId, position);
                           Ctl().notifyUserChanged();
                         },
                     .systemIcon = true,
                     .children = {}});
  }
  MenuItem separator;
  separator.separator = true;
  items.push_back(separator);
  auto const snap = Ctl().snap;
  int const index = snap ? snap->indexOf(id) : -1;
  if (index >= 0) {
    auto const track = snap->tracks[static_cast<size_t>(index)];
    if (!hideGoTo) {
      items.push_back(
          {.label = Tr(L"Go to Album"),
           .glyph = icon::Album,
           .shortcut = L"",
           .onClick =
               [key = track.albumKey] { OpenDetail(Detail{.kind = Detail::Album, .key = key}); },
           .systemIcon = true,
           .children = {}});
      items.push_back({.label = Tr(L"Go to Artist"),
                       .glyph = icon::Artist,
                       .shortcut = L"",
                       .onClick =
                           [key = track.primaryArtist] {
                             OpenDetail(Detail{.kind = Detail::Artist, .key = key});
                           },
                       .systemIcon = true,
                       .children = {}});
    }
    items.push_back({.label = Tr(L"Delete Track"),
                     .glyph = L"\xE74D",
                     .shortcut = L"",
                     .onClick = [track = track] { ConfirmDeleteTrack(track); },
                     .systemIcon = true,
                     .children = {}});
    items.push_back({.label = Tr(L"Track Details"),
                     .glyph = icon::Info,
                     .shortcut = L"",
                     .onClick = [track = track] { ShowTrackDetails(track); },
                     .systemIcon = true,
                     .children = {}});
    items.push_back({.label = Tr(L"Show in File Explorer"),
                     .glyph = icon::Folder,
                     .shortcut = L"",
                     .onClick = [path = track.path] { ShowTrackInExplorer(path); },
                     .systemIcon = true,
                     .children = {}});
  }
  ShowMenu(items, at);
}

}  // namespace cr
