// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Panels.h"

namespace cr {
std::shared_ptr<Panel> MakeStorageCard();
void TickStorageCard(Panel& card);
}  // namespace cr

