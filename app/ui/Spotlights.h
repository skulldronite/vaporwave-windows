// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Shell.h"

namespace cr {
enum class SpotlightKind : std::uint8_t { RecentlyAdded, MostPlayed, RecentlyPlayed };
const wchar_t* SpotlightTitle(SpotlightKind kind);
const wchar_t* SpotlightGlyph(SpotlightKind kind);
std::vector<int> SpotlightTracks(SpotlightKind kind);
std::shared_ptr<Widget> MakeSpotlightTiles();
void RefreshSpotlightTiles(const Widget& tiles);
std::shared_ptr<Widget> MakeSpotlightArtwork(SpotlightKind kind);
void UpdateSpotlightArtwork(Widget& artwork, const std::vector<int>& tracks);
std::shared_ptr<Page> MakeSpotlightPage(SpotlightKind kind, std::function<void()> back);
}  // namespace cr
