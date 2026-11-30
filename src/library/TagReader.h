#pragma once
#include "library/Track.h"

#include <filesystem>
#include <string>
#include <vector>

namespace vw {

// Extensions the folder scanner picks up (lower case, with the dot).
bool IsScannableExtension(const std::wstring& lowerExt);
// Extensions the app will try to play when the user opens them directly.
bool IsPlayableExtension(const std::wstring& lowerExt);

// Reads tags + technical info (exact duration, sample rate, bit depth, bitrate) and the location of
// embedded cover art. Pure byte-level parsing: no audio is decoded. Returns false when the file can't
// be opened or is a format we can't play (e.g. Opus).
bool ReadTrackInfo(const std::filesystem::path& file, Track& out);

// Embedded (unsynced or LRC-in-tag) lyrics text, or empty.
std::string ReadEmbeddedLyrics(const std::filesystem::path& file);

// Raw bytes of a cover image described by a CoverRef (empty when unavailable).
std::vector<uint8_t> ReadCoverBytes(const Track& track);

// Finds folder.jpg / cover.png / front.jpg ... next to an audio file.
std::string FindFolderCover(const std::filesystem::path& audioFile);

}  // namespace vw
