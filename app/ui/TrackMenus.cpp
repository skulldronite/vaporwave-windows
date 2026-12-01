#include "core/App.h"
#include "ui/Icons.h"
#include "ui/MatIcons.h"
#include "ui/Shell.h"
#include "ui/TrackActions.h"
#include "ui/TrackList.h"
#include "util/Text.h"

namespace cr {

// ------------------------------------------------------------------------------------------------ menus
void ShowAddToPlaylistMenu(vw::TrackId id, Point at) {
    std::vector<MenuItem> items;
    MenuItem const make{.label = L"New playlist...", .glyph = mat::AddCircle, .shortcut = L"", .onClick = [id] {
                            ShowTextDialog(L"New playlist", L"Playlist name", L"", L"Create",
                                           [id](const std::wstring& name) {
                                               std::string const n = vw::Narrow(name);
                                               if (Ctl().user.playlistNameTaken(n)) {
                                                   H()->showToast(L"A playlist with that name already exists");
                                                   return;
                                               }
                                               uint64_t const pid = Ctl().user.createPlaylist(n);
                                               Ctl().user.addToPlaylist(pid, id);
                                               Ctl().notifyUserChanged();
                                               H()->showToast(L"Added to " + name);
                                           });
                        }};
    items.push_back(make);
    if (!Ctl().user.playlists.empty()) {
        MenuItem sep;
        sep.separator = true;
        items.push_back(sep);
    }
    for (auto const& pl : Ctl().user.playlists) {
        uint64_t const pid = pl.id;
        std::wstring const name = Wide(pl.name);
        items.push_back({.label = name, .glyph = L"", .shortcut = L"", .onClick = [pid, id, name = name] {
                             if (Ctl().user.addToPlaylist(pid, id)) {
                                 Ctl().notifyUserChanged();
                                 H()->showToast(L"Added to " + name);
                             } else
                                 H()->showToast(L"Already in " + name);
                         }});
    }
    ShowMenu(items, at);
}

void ShowTrackMenu(vw::TrackId id, Point at, uint64_t playlistId, std::optional<size_t> playlistPosition,
                   bool hideGoTo) {
    std::vector<MenuItem> items;
    items.push_back({.label = L"Play next", .glyph = mat::SkipNext, .shortcut = L"", .onClick = [id] {
                         Ctl().queueTrack(id, true);
                         H()->showToast(L"Playing next");
                     }});
    items.push_back({.label = L"Add to queue", .glyph = mat::QueueMusic, .shortcut = L"", .onClick = [id] {
                         Ctl().queueTrack(id, false);
                         H()->showToast(L"Added to the queue");
                     }});
    items.push_back({.label = L"Add to playlist", .glyph = mat::AddCircle, .shortcut = L"", .onClick = [id, at] {
                         ShowAddToPlaylistMenu(id, at);
                     }});
    bool const fav = Ctl().user.isFavourite(id);
    items.push_back({.label = fav ? L"Remove from favourites" : L"Add to favourites",
                     .glyph = fav ? mat::Favorite : mat::FavoriteBorder,
                     .shortcut = L"",
                     .onClick = [id] { Ctl().toggleFavourite(id); }});
    if (playlistId != 0u && playlistPosition) {
        MenuItem sep;
        sep.separator = true;
        items.push_back(sep);
        items.push_back({.label = L"Remove from this playlist",
                         .glyph = icon::Delete,
                         .shortcut = L"",
                         .onClick =
                             [id, playlistId, position = *playlistPosition] {
                                 auto const* pl = Ctl().user.findPlaylist(playlistId);
                                 if (pl == nullptr || position >= pl->tracks.size() || pl->tracks[position] != id)
                                     return;
                                 Ctl().user.removeFromPlaylist(playlistId, position);
                                 Ctl().notifyUserChanged();
                             },
                         .systemIcon = true});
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
                {.label = L"Go to album",
                 .glyph = icon::Album,
                 .shortcut = L"",
                 .onClick = [key = track.albumKey] { OpenDetail(Detail{.kind = Detail::Album, .key = key}); },
                 .systemIcon = true});
            items.push_back(
                {.label = L"Go to artist",
                 .glyph = icon::Artist,
                 .shortcut = L"",
                 .onClick = [key = track.primaryArtist] { OpenDetail(Detail{.kind = Detail::Artist, .key = key}); },
                 .systemIcon = true});
        }
        items.push_back({.label = L"Show in File Explorer",
                         .glyph = icon::Folder,
                         .shortcut = L"",
                         .onClick = [path = track.path] { ShowTrackInExplorer(path); },
                         .systemIcon = true});
    }
    ShowMenu(items, at);
}

}  // namespace cr
