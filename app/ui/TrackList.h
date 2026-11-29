#pragma once
// A scrolling list of songs: used by the Tracks, Favourites, album, artist, genre and playlist pages. It shows a window onto a list of
// library indices, plays from a row when it is clicked, highlights the playing song, and has the standard right-click menu.
#include "app/Controller.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"

namespace cr {

class TrackList : public ScrollView {
public:
    TrackList();
    void setIndices(std::vector<int> idx, bool keepScroll = false);
    const std::vector<int>& indices() const { return m_idx; }
    void rebind();                                 // favourites / playing song changed: refill the visible rows

    // options
    bool showHeart = false;                        // Favourites: a heart on every row
    uint64_t playlistId = 0;                       // inside a playlist: the menu gets "Remove from playlist"
    std::function<void(vw::TrackId)> onHeart;      // the heart was clicked
    std::function<double(vw::TrackId)> ringStart;  // time its un-favouriting began (0: not counting down)
    std::function<std::wstring(int pos)> bubbleFor;     // the letter shown while dragging the scroll bar
    std::function<void(int pos)> onPlay;           // default: play the list from this row

private:
    void bindRow(TrackRow& row, int pos);
    std::shared_ptr<VirtualItems> m_items;
    std::vector<int> m_idx;
};

// the standard menus
void ShowTrackMenu(vw::TrackId id, Point at, uint64_t playlistId = 0);
void ShowAddToPlaylistMenu(vw::TrackId id, Point at);

} // namespace cr
