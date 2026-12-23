// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The system file and folder dialogs.
#include <windows.h>

#include <string>
#include <vector>

namespace cr {

std::vector<std::wstring> PickPaths(HWND owner, bool folder, bool multi, bool images = false);
// Where to save a backup, or which one to open; empty when cancelled.
std::wstring PickBackupFile(HWND owner, bool save);
std::wstring PickAudioDestination(HWND owner, const std::wstring& name,
                                  const wchar_t* extension);

}  // namespace cr
