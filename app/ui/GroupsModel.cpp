// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/GroupsModel.h"

#include "core/App.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <algorithm>
#include <utility>
namespace cr::groups_detail {
std::vector<Group> BuildGroups(Kind kind, const std::string& filter, const std::wstring& sortName,
                               bool ascending) {
  std::vector<Group> groups;
  auto const snap = Ctl().snap;
  if (!snap) return {};
  switch (kind) {
    case Kind::Albums:
      for (const auto& a : snap->albums) {
        if (a.tracks.empty()) continue;
        Group g;
        g.title = a.name;
        g.subtitle = a.artist + ((a.year != 0) ? "  -  " + std::to_string(a.year) : "");
        g.coverTrack = a.coverTrack;
        g.count = static_cast<int>(a.tracks.size());
        g.year = a.year;
        g.added = a.latestAdded;
        g.artistLower = vw::Lower(a.artist);
        g.detail = Detail{.kind = Detail::Album,
                          .key = snap->tracks[static_cast<size_t>(a.tracks[0])].albumKey,
                          .id = 0};
        groups.push_back(std::move(g));
      }
      break;
    case Kind::Artists:
      for (const auto& a : snap->artists) {
        Group g;
        g.title = a.name;
        g.subtitle = std::to_string(a.albumCount) + (a.albumCount == 1 ? " album" : " albums") +
                     "  -  " + std::to_string(a.tracks.size()) +
                     (a.tracks.size() == 1 ? " song" : " songs");
        g.coverTrack = a.coverTrack;
        g.count = static_cast<int>(a.tracks.size());
        g.albumCount = a.albumCount;
        g.added = a.latestAdded;
        g.detail = Detail{.kind = Detail::Artist, .key = a.name, .id = 0};
        groups.push_back(std::move(g));
      }
      break;
    case Kind::Genres:
      for (const auto& a : snap->genres) {
        Group g;
        g.title = a.name;
        g.subtitle = std::to_string(a.tracks.size()) + (a.tracks.size() == 1 ? " song" : " songs");
        g.coverTrack = a.coverTrack;
        g.count = static_cast<int>(a.tracks.size());
        g.added = a.latestAdded;
        g.detail = Detail{.kind = Detail::Genre, .key = a.name, .id = 0};
        groups.push_back(std::move(g));
      }
      break;
    case Kind::Playlists:
      for (const auto& p : Ctl().user.playlists) {
        Group g;
        g.title = p.name;
        g.subtitle = std::to_string(p.tracks.size()) + (p.tracks.size() == 1 ? " song" : " songs");
        g.count = static_cast<int>(p.tracks.size());
        double duration = 0;
        int first = -1;
        for (auto const id : p.tracks) {
          int const index = snap->indexOf(id);
          if (index < 0) continue;
          duration += snap->tracks[static_cast<size_t>(index)].durationSec;
          if (first < 0) first = index;
        }
        if (duration > 0) g.subtitle += "  -  " + vw::FormatTotalDuration(duration);
        g.customArt = p.customArt;
        int ci = (p.coverTrack != 0u) ? snap->indexOf(p.coverTrack) : -1;
        if (ci < 0) ci = first;
        g.coverTrack = ci;
        g.detail = Detail{.kind = Detail::Playlist, .key = "", .id = p.id};
        groups.push_back(std::move(g));
      }
      break;
  }
  for (auto& g : groups)
    g.titleLower = vw::Lower(g.title);
  if (!filter.empty())
    std::erase_if(groups, [&](const Group& g) {
      return !vw::ContainsNoCase(g.titleLower, filter) &&
             !vw::ContainsNoCase(vw::Lower(g.subtitle), filter);
    });
  std::ranges::stable_sort(groups, [&](const Group& a, const Group& b) {
    int c = 0;
    const wchar_t* name = sortName.c_str();
    if (!wcscmp(name, L"Name"))
      c = vw::CompareNoCase(a.title, b.title);
    else if (!wcscmp(name, L"Artist")) {
      c = a.artistLower.compare(b.artistLower);
      if (!c) c = vw::CompareNoCase(a.title, b.title);
    } else if (!wcscmp(name, L"Year")) {
      if (a.year != b.year)
        c = a.year < b.year ? -1 : 1;
      else
        c = vw::CompareNoCase(a.title, b.title);
    } else if (!wcscmp(name, L"Most Tracks") || !wcscmp(name, L"Least Tracks")) {
      if (a.count == b.count) return vw::CompareNoCase(a.title, b.title) < 0;
      return !wcscmp(name, L"Most Tracks") ? a.count > b.count : a.count < b.count;
    } else if (!wcscmp(name, L"Albums")) {
      if (a.albumCount != b.albumCount)
        c = a.albumCount > b.albumCount ? -1 : 1;
      else
        c = vw::CompareNoCase(a.title, b.title);
    } else if (!wcscmp(name, L"Songs")) {
      if (a.count != b.count)
        c = a.count < b.count ? -1 : 1;
      else
        c = vw::CompareNoCase(a.title, b.title);
    } else if (!wcscmp(name, L"Date Added")) {
      if (a.added != b.added)
        c = a.added < b.added ? -1 : 1;
      else
        c = vw::CompareNoCase(a.title, b.title);
    }
    return ascending ? c < 0 : c > 0;
  });

  return groups;
}
}  // namespace cr::groups_detail
