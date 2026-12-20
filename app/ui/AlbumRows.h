// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "library/Library.h"
#include "ui/Cards.h"

namespace cr {

// Display rows are separate from playback positions: disc headings never enter the queue.
struct AlbumRowEntry {
  int position = -1;  // -1: a heading; otherwise a position in the complete album order
  std::wstring label;
};
std::vector<AlbumRowEntry> BuildAlbumRows(const vw::LibrarySnapshot& snap,
                                          const std::vector<int>& indices,
                                          bool groupDiscs = true);

class AlbumListRow : public Widget {
 public:
  AlbumListRow();
  void arrange(Rect r) override;
  void setEntry(const AlbumRowEntry& entry);
  TrackRow& track() { return *m_track; }

 private:
  std::shared_ptr<Label> m_heading;
  std::shared_ptr<TrackRow> m_track;
};

}  // namespace cr
