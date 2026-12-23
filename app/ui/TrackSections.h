// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Scroll.h"

namespace cr {
std::shared_ptr<Widget> MakeStickyTrackSections(std::shared_ptr<Widget> hero,
                                                std::shared_ptr<Widget> toolbar,
                                                std::shared_ptr<Widget> body);
// One scroll content tree, with independently virtualized leading sections and song rows.
std::shared_ptr<Widget> MakeTrackSections(std::shared_ptr<Widget> leading,
                                          std::shared_ptr<Widget> tracks);
}  // namespace cr
