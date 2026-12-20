// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Shell.h"

namespace cr {
// Resolve a stable group identity against the current snapshot when an action is chosen.
void PlayGroup(const Detail& group, bool shuffle = false);
void ShowGroupMenu(const Detail& group, Point at);
}  // namespace cr
