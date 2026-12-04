#pragma once
#include "gfx/Image.h"

#include <filesystem>

namespace cr {
bool SaveSquarePng(const DecodedImage& img, float sx, float sy, float side,
                   const std::filesystem::path& out);
}  // namespace cr
