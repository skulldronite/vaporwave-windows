// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Cards.h"

namespace cr {
void ShowPlaylistCardMenu(uint64_t id, Point at);
void PlayPlaylist(uint64_t id, bool shuffle = false);
void RenamePlaylist(uint64_t id);
void DeletePlaylist(uint64_t id, const std::function<void()>& onDeleted = {});
void AddPlaylistActions(Widget& actions, uint64_t id, const std::function<void()>& onDeleted);
std::shared_ptr<Widget> MakePlaylistCover(std::shared_ptr<ImageView> image, uint64_t id);
}  // namespace cr
