// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
// The bridge between the interface and the application core (src/): the controller that owns the
// audio engine, library, user data and queue, plus the small helpers every screen uses (sorting,
// "is this the playing track", cover pictures).
#include "app/Controller.h"
#include "gfx/Image.h"
#include "gfx/CoverDiskCache.h"
#include "ui/Cards.h"

#include <string>
#include <vector>

namespace cr {

vw::Controller& Ctl();
bool HasCtl();
const wchar_t* SortGlyph(const wchar_t* label);  // a Segoe icon for a sort option's name
void SetController(vw::Controller* c);

enum class TrackSort : std::uint8_t { Title, Artist, Album, DateAdded, Duration, Year };
const wchar_t* TrackSortName(TrackSort s);
std::vector<int> AllTrackIndices();
std::vector<int> SortedTracks(const std::vector<int>& source, TrackSort sort, bool asc);
std::vector<int> OrderedAlbumTracks(const vw::AlbumInfo& a);
wchar_t JumpLetter(const std::string& s);
bool IsCurrent(vw::TrackId id);

std::wstring Wide(const std::string& s);

// the picture of a track at about `px` pixels wide: the key to cache it under and how to decode it
// on a worker thread
void FillCover(ItemData& d, const vw::Track& t, int px, CoverUse use = CoverUse::Global);
// External song covers and custom playlist art share the same memory/disk pipeline.
void FillFileCover(ItemData& d, const std::string& path, int px,
                   CoverUse use = CoverUse::Global);

}  // namespace cr
