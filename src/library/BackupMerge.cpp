// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/Backup.h"
#include "util/Text.h"

#include <algorithm>
#include <iterator>
#include <map>

namespace vw {
namespace {

using Values = std::map<std::string, std::string>;
using Kind = MergeConflict::Kind;

Values AsMap(const std::vector<std::pair<std::string, std::string>>& list) {
  return {list.begin(), list.end()};
}

template <class List>
auto FindNamed(List& list, const std::string& name) {
  return std::ranges::find_if(
      list, [wanted = Lower(name)](const auto& item) { return Lower(item.name) == wanted; });
}

std::string GainsText(const std::array<float, 10>& gains) {
  std::string out;
  for (float const g : gains)
    out += (out.empty() ? "" : " ") + std::to_string(g).substr(0, 4);
  return out;
}

bool TakeTheirs(const std::vector<MergeConflict>& answers, Kind kind, const std::string& name) {
  return std::ranges::any_of(answers, [&](const MergeConflict& c) {
    return c.kind == kind && c.name == name && c.takeTheirs;
  });
}

template <class Item, class Same>
void Append(std::vector<Item>& into, const std::vector<Item>& more, Same same) {
  // `into` grows as this runs, so a repeat inside `more` is added only once
  std::ranges::copy_if(more, std::back_inserter(into), [&](const Item& item) {
    return std::ranges::none_of(into, [&](const Item& have) { return same(have, item); });
  });
}

}  // namespace

std::vector<MergeConflict> FindConflicts(const Backup& mine, const Backup& theirs) {
  std::vector<MergeConflict> out;
  Values const usual = AsMap(CaptureSettings(Settings{}));
  Values const other = AsMap(theirs.settings);
  for (auto const& [name, value] : mine.settings) {
    auto const b = other.find(name);
    auto const d = usual.find(name);
    // the undo copy of the visualizer is not something to ask about
    if (b == other.end() || d == usual.end() || name.starts_with("VisualizerUndo")) continue;
    if (value != b->second && value != d->second && b->second != d->second)
      out.push_back({.kind = Kind::Setting, .name = name, .mine = value, .theirs = b->second});
  }
  for (auto const& preset : mine.eqPresets) {
    auto const b = FindNamed(theirs.eqPresets, preset.name);
    if (b != theirs.eqPresets.end() && b->gains != preset.gains)
      out.push_back({.kind = Kind::EqPreset,
                     .name = preset.name,
                     .mine = GainsText(preset.gains),
                     .theirs = GainsText(b->gains)});
  }
  for (auto const& list : mine.playlists) {
    auto const b = FindNamed(theirs.playlists, list.name);
    if (b != theirs.playlists.end() && !list.picture.empty() && !b->picture.empty() &&
        list.picture != b->picture)
      out.push_back({.kind = Kind::PlaylistPicture, .name = list.name, .mine = {}, .theirs = {}});
  }
  return out;
}

void MergeBackups(const Backup& mine, const Backup& theirs,
                  const std::vector<MergeConflict>& answers, Backup& out) {
  out = mine;
  Values const usual = AsMap(CaptureSettings(Settings{}));
  Values const other = AsMap(theirs.settings);
  for (auto& [name, value] : out.settings) {
    auto const b = other.find(name);
    if (b == other.end()) continue;
    auto const d = usual.find(name);
    bool const onlyTheirs = d != usual.end() && value == d->second;
    if (onlyTheirs || TakeTheirs(answers, Kind::Setting, name)) value = b->second;
  }
  Append(out.folders, theirs.folders,
         [](const std::string& a, const std::string& b) { return Lower(a) == Lower(b); });
  for (auto const& preset : theirs.eqPresets) {
    auto const a = FindNamed(out.eqPresets, preset.name);
    if (a == out.eqPresets.end())
      out.eqPresets.push_back(preset);
    else if (TakeTheirs(answers, Kind::EqPreset, a->name))
      a->gains = preset.gains;
  }
  out.songs.insert(theirs.songs.begin(), theirs.songs.end());
  out.favourites.insert(theirs.favourites.begin(), theirs.favourites.end());
  for (auto const& list : theirs.playlists) {
    auto const a = FindNamed(out.playlists, list.name);
    if (a == out.playlists.end()) {
      out.playlists.push_back(list);
      continue;
    }
    Append(a->tracks, list.tracks, [](TrackId x, TrackId y) { return x == y; });
    if (a->picture.empty() && a->coverTrack == 0) {
      a->picture = list.picture;
      a->coverTrack = list.coverTrack;
    } else if (TakeTheirs(answers, Kind::PlaylistPicture, a->name)) {
      a->picture = list.picture;
    }
  }
  for (auto const& [id, stat] : theirs.stats) {
    PlayStat& s = out.stats[id];
    // the larger count, not the sum: merging the same backup twice must change nothing
    s = {.count = std::max(s.count, stat.count), .last = std::max(s.last, stat.last)};
  }
  Append(out.recents, theirs.recents,
         [](const RecentFile& a, const RecentFile& b) { return Lower(a.path) == Lower(b.path); });
  std::ranges::stable_sort(out.recents, std::ranges::greater{}, &RecentFile::openedAt);
  if (out.recents.size() > 20) out.recents.resize(20);
  Append(out.searchHistory, theirs.searchHistory,
         [](const std::string& a, const std::string& b) { return Lower(a) == Lower(b); });
  if (out.searchHistory.size() > 3) out.searchHistory.resize(3);
}

}  // namespace vw
