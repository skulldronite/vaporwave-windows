#include "ui/TrackList.h"

#include "core/App.h"
#include "ui/MatIcons.h"
#include "util/Text.h"

#include <algorithm>
#include <utility>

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

void ShowTrackMenu(vw::TrackId id, Point at, uint64_t playlistId, std::optional<size_t> playlistPosition) {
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
        items.push_back({.label = L"Remove from playlist",
                         .glyph = L"",
                         .shortcut = L"",
                         .onClick = [id, playlistId, position = *playlistPosition] {
                             auto const* pl = Ctl().user.findPlaylist(playlistId);
                             if (pl == nullptr || position >= pl->tracks.size() || pl->tracks[position] != id) return;
                             Ctl().user.removeFromPlaylist(playlistId, position);
                             Ctl().notifyUserChanged();
                         }});
    }
    ShowMenu(items, at);
}

// ------------------------------------------------------------------------------------------------ the list
TrackList::TrackList() {
    flex = 1;
    m_items = std::make_shared<VirtualItems>();
    m_items->itemHeight = 56;
    m_items->gapY = 2;
    m_items->padding = Insets(16, 4, 8, 20);
    m_items->create = [] { return std::make_shared<TrackRow>(); };
    m_items->bind = [this](Widget& w, int i) { bindRow(dynamic_cast<TrackRow&>(w), i); };
    setContent(m_items);
    a11y.role = Role::List;
    a11y.name = L"Tracks";
    bubbleText = [this](float offset) -> std::wstring {
        if (m_idx.empty() || !bubbleFor) return L"";
        int const pos = std::clamp(static_cast<int>((offset - 4) / 58.0f), 0, static_cast<int>(m_idx.size()) - 1);
        return bubbleFor(pos);
    };
}

void TrackList::setIndices(std::vector<int> idx, bool keepScroll, std::vector<size_t> playlistPositions) {
    float const off = offset();
    m_idx = std::move(idx);
    m_playlistPositions = std::move(playlistPositions);
    m_items->setCount(static_cast<int>(m_idx.size()));
    scrollTo(keepScroll ? off : 0, false);
}

void TrackList::rebind() {
    m_items->rebind();
}

void TrackList::bindRow(TrackRow& row, int pos) {
    if (!Ctl().snap || pos < 0 || std::cmp_greater_equal(pos, m_idx.size())) return;
    const vw::Track& t = Ctl().snap->tracks[static_cast<size_t>(m_idx[static_cast<size_t>(pos)])];
    ItemData d;
    d.title = Wide(t.title);
    d.subtitle = Wide(t.artist);
    d.extra = Wide(t.album);
    d.duration = Wide(vw::FormatDuration(t.durationSec));
    FillCover(d, t, 96);
    row.setData(d, false);
    row.setCurrent(IsCurrent(t.id));
    vw::TrackId const id = t.id;
    row.setHeart(showHeart, Ctl().user.isFavourite(id), ringStart ? ringStart(id) : 0.0);
    row.onClick = [this, pos] {
        if (onPlay)
            onPlay(pos);
        else
            Ctl().playIndices(m_idx, pos);
    };
    row.onHeart = [this, id] {
        if (onHeart) onHeart(id);
    };
    std::optional<size_t> playlistPosition;
    if (std::cmp_less(pos, m_playlistPositions.size()))
        playlistPosition = m_playlistPositions[static_cast<size_t>(pos)];
    row.onContext = [id, pid = playlistId, playlistPosition](Point at) {
        ShowTrackMenu(id, at, pid, playlistPosition);
    };
}

}  // namespace cr
