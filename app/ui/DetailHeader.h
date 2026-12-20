// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

namespace cr {
// Back, artwork, text and actions; action rows wrap beneath the artwork on narrow pages.
std::shared_ptr<Widget> MakeDetailHeader();
std::shared_ptr<Widget> MakeDetailActions();
std::shared_ptr<Button> MakeArtistLink();
void SetArtistLinkText(Button& link, const std::wstring& name);
}  // namespace cr
