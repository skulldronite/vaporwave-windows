// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Choosing artwork for a playlist: one of its songs' covers, or an image file cropped to a square.
#include <cstdint>

namespace cr {

struct Point;
void ShowPlaylistArtwork(uint64_t pid);
void ShowPlaylistArtworkMenu(uint64_t pid, Point at);

}  // namespace cr
