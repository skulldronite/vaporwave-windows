// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Decoding images (PNG, JPEG, ...) into Direct2D bitmaps. Decoding is the slow part and can run on
// any thread; the bitmap itself is created on the UI thread from the decoded pixels.
#include "gfx/Gfx.h"

#include <string>
#include <vector>

namespace cr {

struct DecodedImage {
  UINT width = 0, height = 0;
  std::vector<uint8_t> bgra;     // premultiplied, 4 bytes per pixel
  float accent[3] = {-1, 0, 0};  // the picture's dominant colour (r, g, b 0..1); [0] < 0: unknown
  [[nodiscard]] bool ok() const { return width > 0 && height > 0; }
};

// any thread (needs COM initialised on that thread); targetWidth > 0 scales down while decoding
DecodedImage DecodeImageFile(const wchar_t* path, UINT targetWidth = 0);
DecodedImage DecodeImageMemory(const void* data, size_t size, UINT targetWidth = 0);

// UI thread
ComPtr<ID2D1Bitmap1> MakeBitmap(Gfx const& gfx, const DecodedImage& img);

}  // namespace cr
