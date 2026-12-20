// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "gfx/Image.h"

#include <filesystem>

namespace cr {
bool SaveSquarePng(const DecodedImage& img, float sx, float sy, float side,
                   const std::filesystem::path& out);
}  // namespace cr
