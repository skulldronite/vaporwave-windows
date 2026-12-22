// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ArtDialogs.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/PlaylistActions.h"
#include "util/I18n.h"

namespace cr {
void ShowPlaylistCardMenu(uint64_t id, Point at) {
  ShowMenu({{.label = Tr(L"Play"),
             .glyph = icon::Play,
             .shortcut = L"",
             .onClick = [id] { PlayPlaylist(id); },
             .systemIcon = true,
             .children = {}},
            {.label = Tr(L"Shuffle"),
             .glyph = icon::Shuffle,
             .shortcut = L"",
             .onClick = [id] { PlayPlaylist(id, true); },
             .systemIcon = true,
             .children = {}},
            {.label = {},
             .glyph = {},
             .shortcut = {},
             .onClick = nullptr,
             .separator = true,
             .children = {}},
            {.label = Tr(L"Change Artwork..."),
             .glyph = icon::Edit,
             .shortcut = L"",
             .onClick = [id] { ShowPlaylistArtwork(id); },
             .systemIcon = true,
             .children = {}},
            {.label = Tr(L"Rename"),
             .glyph = icon::Edit,
             .shortcut = L"",
             .onClick = [id] { RenamePlaylist(id); },
             .systemIcon = true,
             .children = {}},
            {.label = Tr(L"Delete"),
             .glyph = icon::Delete,
             .shortcut = L"",
             .onClick = [id] { DeletePlaylist(id); },
             .systemIcon = true,
             .children = {}}},
           at);
}
}  // namespace cr
