// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/GroupActions.h"

#include "core/App.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "util/I18n.h"

#include <algorithm>

namespace cr {
namespace {
std::vector<int> GroupTracks(const Detail& group) {
  auto const snapshot = Ctl().snap;
  if (!snapshot) return {};
  switch (group.kind) {
    case Detail::Album: {
      auto const found = std::ranges::find_if(snapshot->albums, [&](const auto& album) {
        return !album.tracks.empty() &&
               snapshot->tracks[static_cast<size_t>(album.tracks.front())].albumKey == group.key;
      });
      if (found != snapshot->albums.end()) return OrderedAlbumTracks(*found);
      break;
    }
    case Detail::Artist: {
      auto const found = std::ranges::find(snapshot->artists, group.key, &vw::ArtistInfo::name);
      if (found != snapshot->artists.end())
        return SortedTracks(found->tracks, TrackSort::Album, true);
      break;
    }
    case Detail::Genre: {
      auto const found = std::ranges::find(snapshot->genres, group.key, &vw::GenreInfo::name);
      if (found != snapshot->genres.end())
        return SortedTracks(found->tracks, TrackSort::Artist, true);
      break;
    }
    case Detail::Spotlight:
    case Detail::Playlist:
      break;
  }

  return {};
}

void QueueGroup(const Detail& group, bool next) {
  auto const tracks = GroupTracks(group);
  if (tracks.empty()) {
    H()->showToast(Tr(L"This group is no longer in the library"));
    return;
  }
  Ctl().queueTracks(Ctl().idsOf(tracks), next);
}
}  // namespace

void PlayGroup(const Detail& group, bool shuffle) {
  auto const tracks = GroupTracks(group);
  if (tracks.empty()) {
    H()->showToast(Tr(L"This group is no longer in the library"));
    return;
  }
  if (shuffle)
    Ctl().shuffleIndices(tracks);
  else
    Ctl().playIndices(tracks, 0);
}

void ShowGroupMenu(const Detail& group, Point at) {
  ShowMenu({{.label = Tr(L"Play"),
             .glyph = icon::Play,
             .shortcut = L"",
             .onClick = [group = group] { PlayGroup(group); },
             .systemIcon = true,
             .children = {}},
            {.label = Tr(L"Shuffle"),
             .glyph = icon::Shuffle,
             .shortcut = L"",
             .onClick = [group = group] { PlayGroup(group, true); },
             .systemIcon = true,
             .children = {}},
            {.label = Tr(L"Play Next"),
             .glyph = icon::PlayNext,
             .shortcut = L"",
             .onClick = [group = group] { QueueGroup(group, true); },
             .systemIcon = true,
             .children = {}},
            {.label = Tr(L"Add to Queue"),
             .glyph = icon::Queue,
             .shortcut = L"",
             .onClick = [group = group] { QueueGroup(group, false); },
             .systemIcon = true,
             .children = {}},
            {.label = Tr(L"Open"),
             .glyph = icon::ChevronRight,
             .shortcut = L"",
             .onClick = [group = group] { OpenDetail(group); },
             .systemIcon = true,
             .children = {}}},
           at);
}
}  // namespace cr
