// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A scrolling list of songs: used by the Tracks, Favourites, album, artist, genre and playlist
// pages. It shows a window onto a list of library indices, plays from a row when it is clicked,
// highlights the playing song, and has the standard right-click menu.
#include "app/Controller.h"
#include "ui/AlbumRows.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"

#include <cstddef>
#include <optional>

namespace cr {

class TrackList : public ScrollView {
 public:
  explicit TrackList(bool album = false, std::shared_ptr<Widget> leading = nullptr);
  void setIndices(std::vector<int> idx, bool keepScroll = false,
                  std::vector<size_t> playlistPositions = {});
  const std::vector<int>& indices() const { return m_idx; }
  void rebind();  // favourites / playing song changed: refill the visible rows
  void setSections(std::shared_ptr<Widget> hero, std::shared_ptr<Widget> toolbar,
                   std::shared_ptr<Widget> leading = nullptr,
                   std::shared_ptr<Widget> footer = nullptr);
  void paint(Painter& painter) override;
  void arrange(Rect rect) override;
  void beginRemoval(vw::TrackId id);
  bool isRemoving(vw::TrackId id) const;
  bool finishRemovals();  // true when a departure completed or was restored as a favourite

  // options
  bool animateFiltering = false;  // Search: reconcile visible tracks by identity.
  int highlightRow = -1;
  bool albumColumn = true;
  bool groupDiscs = true;   // natural album order keeps disc headings; explicit sorting omits them
  bool hideGoTo = false;    // album pages omit the album/artist navigation actions
  bool showHeart = false;   // Favourites: a heart on every row
  uint64_t playlistId = 0;  // inside a playlist: the menu gets "Remove from playlist"
  std::function<void(vw::TrackId)> onHeart;  // the heart was clicked
  std::function<double(vw::TrackId)>
      ringStart;  // time its un-favouriting began (0: not counting down)
  std::function<std::wstring(int pos)> bubbleFor;  // the letter shown while dragging the scroll bar
  std::function<void(int pos)> onPlay;             // default: play the list from this row

 private:
  void bindRow(TrackRow& row, int pos);
  float removalProgress(vw::TrackId id) const;
  void syncRemovalLayout();
  std::unordered_map<vw::TrackId, double> m_removing;
  vw::TrackId m_restoreFocusId = 0;
  std::shared_ptr<const vw::LibrarySnapshot> m_boundSnapshot;
  std::shared_ptr<VirtualItems> m_items;
  std::vector<int> m_idx;
  bool m_album;
  std::vector<AlbumRowEntry> m_albumRows;
  std::vector<size_t>
      m_playlistPositions;  // displayed row -> original position, including missing playlist tracks
};

// the standard menus
void ShowTrackMenu(vw::TrackId id, Point at, uint64_t playlistId = 0,
                   std::optional<size_t> playlistPosition = std::nullopt, bool hideGoTo = false);
void ShowAddToPlaylistMenu(vw::TrackId id, Point at);

}  // namespace cr
