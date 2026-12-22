// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The list of languages that opens from the Settings tile.

namespace cr {
// Opens the picker as a dialog (it fades and slides in, and out again when closed). Choosing a
// language closes it, then switches the whole interface once the close animation has played.
void ShowLanguagePicker();
}  // namespace cr
