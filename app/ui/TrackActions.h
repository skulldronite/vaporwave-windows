#pragma once
#include <string>
#include "library/Track.h"

namespace cr {
bool MoveTrackFileToRecycleBin(const std::wstring& path);
void ConfirmDeleteTrack(const vw::Track& track);
void ShowTrackRecovery();
void ShowTrackInExplorer(const std::string& path);
}  // namespace cr
