// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Changing the language while the app runs: the choice is saved and the whole interface is built
// again so every text, tooltip and screen-reader name shows the new language at once.
#include <functional>
#include <string>

namespace cr {

// main() tells the app how to build the interface again (a fresh Shell on the same window).
void SetInterfaceRebuilder(std::function<void()> rebuild);
// Something outside the widgets (the taskbar buttons) shows texts too: it is told after a switch.
void OnLanguageChanged(std::function<void()> listener);
// Makes `code` the language, saves it and rebuilds the interface. Call it outside of input and
// paint handling (from H()->defer): the old interface is destroyed while this runs.
void ChangeLanguage(const std::string& code);
// Builds the interface again after many settings changed at once (a restored backup). The same
// rule about where to call it applies.
void RebuildInterface();

}  // namespace cr
