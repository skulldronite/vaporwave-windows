// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AlbumRows.h"

#include "ui/EmptyState.h"
#include "util/I18n.h"

#include <algorithm>
#include <iterator>
#include <set>

namespace cr {

std::vector<AlbumRowEntry> BuildAlbumRows(const vw::LibrarySnapshot& snap,
                                          const std::vector<int>& indices, bool groupDiscs) {
  std::set<int> discs;
  std::ranges::transform(indices, std::inserter(discs, discs.end()),
                         [&](int index) { return snap.tracks[static_cast<size_t>(index)].discNo; });
  std::vector<AlbumRowEntry> rows;
  int previousDisc = 0;
  int discPosition = 0;
  for (size_t position = 0; position < indices.size(); ++position) {
    auto const& track = snap.tracks[static_cast<size_t>(indices[position])];
    if (position == 0 || previousDisc != track.discNo) {
      previousDisc = track.discNo;
      discPosition = 0;
      if (groupDiscs && discs.size() > 1)
        rows.push_back(
            {.position = -1, .label = Fmt(L"Disc {}", std::max(1, track.discNo))});
    }
    ++discPosition;
    rows.push_back({.position = static_cast<int>(position),
                    .label = std::to_wstring(track.trackNo > 0 ? track.trackNo : discPosition)});
  }
  return rows;
}

AlbumListRow::AlbumListRow() : m_track(std::make_shared<TrackRow>()) {
  TextStyle style;
  style.size = 15;
  style.weight = 700;
  m_heading = std::make_shared<Label>(L"", style);
  m_heading->accent = true;
  m_track->albumColumn = false;  // VirtualItems arranges a new row before binding it.
  add(m_heading);
  add(m_track);
}

void AlbumListRow::arrange(Rect r) {
  m_bounds = r;
  m_heading->arrange(Rect{.x = 12, .y = 22, .w = std::max(0.0f, r.w - 24), .h = 24});
  m_track->arrange(localBounds());
}

void AlbumListRow::setEntry(const AlbumRowEntry& entry) {
  bool const heading = entry.position < 0;
  SetPageSectionVisible(*m_track, !heading);
  SetPageSectionVisible(*m_heading, heading);
  if (heading) {
    m_heading->setTextNoLayout(entry.label);
    m_track->onClick = {};
    m_track->onContext = {};
    m_track->onHeart = {};
  } else
    m_track->setNumber(entry.label);
}

}  // namespace cr
