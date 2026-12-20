// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <string>
#include <vector>

namespace vw {

extern const char* const kUnknownGenre;

// Port of the Android app's parseGenres(): blank / "unknown" tags become "Unknown"; a tag listing
// several genres separated by ';' (or a NUL) yields each genre AND the combined string. '/' is
// deliberately not a separator ("R&B/Soul", "Hip-Hop/Rap" are real genres).
std::vector<std::string> ParseGenres(const std::string& raw);

// ID3v1 genre number -> name ("" when out of range).
const char* Id3v1GenreName(int id);

// Resolves "(17)", "(17)Rock", "17", "(RX)" style TCON values into plain text.
std::string ResolveId3Genre(const std::string& rawIn);

}  // namespace vw
