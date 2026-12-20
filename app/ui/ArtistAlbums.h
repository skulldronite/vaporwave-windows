// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Cards.h"
#include "ui/Scroll.h"
#include "ui/Shell.h"

namespace cr {
// The artist's album cards followed by the All songs heading, inside the song list's scroll view.
class ArtistAlbums : public Widget, public ViewportAware {
 public:
  ArtistAlbums();
  void setArtist(const std::string& artist, size_t songCount);
  Size measure(Size avail) override;
  void arrange(Rect r) override;
  void setViewport(float top, float viewHeight) override;

 private:
  struct Album {
    ItemData data;
    Detail detail;
  };
  std::shared_ptr<Label> m_title, m_allSongs, m_count;
  std::shared_ptr<VirtualItems> m_grid;
  std::vector<Album> m_albums;
  float m_gridTop = 0, m_gridHeight = 0, m_top = 0, m_viewHeight = 0;
};
}  // namespace cr
