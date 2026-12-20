// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Making Vaporwave a candidate for "Open with" / default app for the audio formats it plays,
// opening files handed to it on the command line, and keeping to one running window (a second
// launch forwards its files).
#include <windows.h>

#include <string>
#include <vector>

namespace cr {

// Paths on the command line (everything that is not a --option).
std::vector<std::wstring> CommandLineFiles();

// If another Vaporwave window is already running, sends it `files` (and brings it to the front) and
// returns true: the caller should exit. Otherwise claims the one-instance lock and returns false.
bool ForwardToRunningInstance(const std::vector<std::wstring>& files);

// Reads the message another instance sends (WM_COPYDATA); returns false when it is not one of ours.
bool ParseForwardedFiles(LPARAM lp, std::vector<std::string>& utf8Files);

// Writes the per-user registry entries that list Vaporwave under Settings > Default apps and in
// "Open with".
void RegisterFileAssociations();

// Registers, then opens the Windows Default apps page so the user can pick Vaporwave
// (Windows does not let an app make itself the default).
void OpenDefaultAppsSettings();

}  // namespace cr
