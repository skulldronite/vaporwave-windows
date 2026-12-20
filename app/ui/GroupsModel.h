// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Shell.h"

namespace cr::groups_detail {
struct Group {
  std::string title, subtitle, artistLower, titleLower;
  int coverTrack = -1;    // snapshot index of the song whose cover is shown
  std::string customArt;  // a playlist's own picture
  int count = 0, albumCount = 0, year = 0;
  int64_t added = 0;
  Detail detail;
};

enum class Kind : std::uint8_t { Albums = 0, Artists = 1, Genres = 2, Playlists = 3 };

std::vector<Group> BuildGroups(Kind kind, const std::string& filter, const std::wstring& sortName,
                               bool ascending);
}  // namespace cr::groups_detail
