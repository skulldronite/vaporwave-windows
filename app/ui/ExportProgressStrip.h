// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"
namespace cr {
std::shared_ptr<Widget> MakeExportProgressStrip();
void TickBackgroundExports();
}  // namespace cr
