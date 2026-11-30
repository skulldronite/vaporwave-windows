#include "ui/TrackList.h"

#include "core/App.h"
#include "ui/MatIcons.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {

// ------------------------------------------------------------------------------------------------ menus
void ShowAddToPlaylistMenu(vw::TrackId id, Point at) {
    std::vector<MenuItem> items;
    MenuItem make{L"New playlist...", mat::AddCircle, L"", [id] {
                      ShowTextDialog(L"New playlist", L"Playlist name", L"", L"Create", [id](const std::wstring& name) {
                          std::string n = vw::Narrow(name);
                          if (Ctl().user.playlistNameTaken(n)) {
                              H()->showToast(L"A playlist with that name already exists");
                              return;
                          }
                          uint64_t pid = Ctl().user.createPlaylist(n);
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
    for (auto& pl : Ctl().user.playlists) {
        uint64_t pid = pl.id;
        std::wstring name = Wide(pl.name);
        items.push_back({name, L"", L"", [pid, id, name] {
                             if (Ctl().user.addToPlaylist(pid, id)) {
                                 Ctl().notifyUserChanged();
                                 H()->showToast(L"Added to " + name);
                             } else
                                 H()->showToast(L"Already in " + name);
                         }});
    }
    ShowMenu(items, at);
}

void ShowTrackMenu(vw::TrackId id, Point at, uint64_t playlistId) {
    std::vector<MenuItem> items;
    items.push_back({L"Play next", mat::SkipNext, L"", [id] {
                         Ctl().queueTrack(id, true);
                         H()->showToast(L"Playing next");
                     }});
    items.push_back({L"Add to queue", mat::QueueMusic, L"", [id] {
                         Ctl().queueTrack(id, false);
                         H()->showToast(L"Added to the queue");
                     }});
    items.push_back({L"Add to playlist", mat::AddCircle, L"", [id, at] { ShowAddToPlaylistMenu(id, at); }});
    bool fav = Ctl().user.isFavourite(id);
    items.push_back({fav ? L"Remove from favourites" : L"Add to favourites", fav ? mat::Favorite : mat::FavoriteBorder,
                     L"", [id] { Ctl().toggleFavourite(id); }});
    if (playlistId) {
        MenuItem sep;
        sep.separator = true;
        items.push_back(sep);
        items.push_back({L"Remove from playlist", L"", L"", [id, playlistId] {
                             if (auto* pl = Ctl().user.findPlaylist(playlistId)) {
                                 for (size_t i = 0; i < pl->tracks.size(); ++i)
                                     if (pl->tracks[i] == id) {
                                         Ctl().user.removeFromPlaylist(playlistId, i);
                                         break;
                                     }
                                 Ctl().notifyUserChanged();
                                 ++Ctl().libSerial;  // lists built from the playlist refresh
                             }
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
    m_items->bind = [this](Widget& w, int i) { bindRow(static_cast<TrackRow&>(w), i); };
    setContent(m_items);
    a11y.role = Role::List;
    a11y.name = L"Tracks";
    bubbleText = [this](float offset) -> std::wstring {
        if (m_idx.empty() || !bubbleFor) return L"";
        int pos = std::clamp((int)((offset - 4) / 58.0f), 0, (int)m_idx.size() - 1);
        return bubbleFor(pos);
    };
}

void TrackList::setIndices(std::vector<int> idx, bool keepScroll) {
    float off = offset();
    m_idx = std::move(idx);
    m_items->setCount((int)m_idx.size());
    scrollTo(keepScroll ? off : 0, false);
}

void TrackList::rebind() {
    m_items->rebind();
}

void TrackList::bindRow(TrackRow& row, int pos) {
    if (!Ctl().snap || pos < 0 || pos >= (int)m_idx.size()) return;
    const vw::Track& t = Ctl().snap->tracks[(size_t)m_idx[(size_t)pos]];
    ItemData d;
    d.title = Wide(t.title);
    d.subtitle = Wide(t.artist);
    d.extra = Wide(t.album);
    d.duration = Wide(vw::FormatDuration(t.durationSec));
    FillCover(d, t, 96);
    row.setData(d, false);
    row.setCurrent(IsCurrent(t.id));
    vw::TrackId id = t.id;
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
    row.onContext = [this, id](Point at) { ShowTrackMenu(id, at, playlistId); };
}

}  // namespace cr
