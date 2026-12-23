// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A small pad of the letters (or other labels) a long list is split into. Choosing one scrolls the
// list straight to it: the controller's equivalent of dragging the scroll bar along the alphabet.
#include "ui/Scroll.h"

namespace cr {
void ShowLetterJump(const std::shared_ptr<ScrollView>& scroll);
}  // namespace cr
