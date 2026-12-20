// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <string>
#include "library/Track.h"

namespace cr {
bool MoveTrackFileToRecycleBin(const std::wstring& path);
void ConfirmDeleteTrack(const vw::Track& track);
void ShowTrackRecovery();
void ShowTrackInExplorer(const std::string& path);
}  // namespace cr
