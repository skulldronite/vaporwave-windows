// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "library/Track.h"

#include <filesystem>
#include <string>
#include <vector>

namespace vw {

// Extensions the folder scanner picks up (lower case, with the dot).
bool IsScannableExtension(const std::wstring& e);
// Extensions the app will try to play when the user opens them directly.
bool IsPlayableExtension(const std::wstring& e);
// A temporary copy the app itself made beside a song (editing, exporting, restoring). Folder walks
// leave these out; they are never deleted, since a leftover backup may be the only good copy.
bool IsOwnWorkingCopy(const std::filesystem::path& path);

// Reads tags + technical info (exact duration, sample rate, bit depth, bitrate) and the location of
// embedded cover art. Pure byte-level parsing: no audio is decoded. Returns false when the file
// can't be opened or is a format we can't play (e.g. Opus).
// `requireAudio` (used by the folder scanner) also rejects an .mp3 that is certainly not audio:
// no MPEG frame in a file whose audio part is small enough to have been searched completely. A
// file opened directly by the user is still accepted, and the player reports the failure.
bool ReadTrackInfo(const std::filesystem::path& file, Track& output, bool requireAudio = false);

// Embedded (unsynced or LRC-in-tag) lyrics text, or empty.
std::string ReadEmbeddedLyrics(const std::filesystem::path& file);

// Raw bytes of a cover image described by a CoverRef (empty when unavailable).
std::vector<uint8_t> ReadCoverBytes(const Track& t);

// Finds folder.jpg / cover.png / front.jpg ... next to an audio file.
std::string FindFolderCover(const std::filesystem::path& audioFile);

}  // namespace vw
