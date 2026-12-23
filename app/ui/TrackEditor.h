// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "library/Track.h"

#include <functional>
namespace cr {
class Widget;
void ShowTrackEditor(const vw::Track& track, Widget* parent = nullptr,
                     std::function<void(const vw::Track&)> saved = {});
}  // namespace cr
