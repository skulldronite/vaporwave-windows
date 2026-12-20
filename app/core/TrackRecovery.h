// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace cr {
struct TrackRecoveryEntry {
  std::string id;
  std::wstring original, backup;
  bool recycled = false;
};
struct TrackFileResult {
  bool ok = false;
  std::wstring error;
};
bool IsNetworkTrack(const std::wstring& path);
bool RecycleLocalTrack(const std::wstring& path, std::wstring* recycledPath = nullptr);
// Called only after explicit permanent-delete confirmation. Local paths are refused.
TrackFileResult PermanentlyDeleteNetworkTrack(const std::wstring& path);
std::vector<TrackRecoveryEntry> ListTrackRecovery();
TrackFileResult RestoreDeletedTrack(const std::string& id);
}  // namespace cr
