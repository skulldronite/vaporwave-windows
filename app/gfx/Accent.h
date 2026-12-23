// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The colour a cover "is": what the player's controls and the glow behind the cover are tinted
// with.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cr {

// `bgra`: premultiplied 8-bit pixels. Writes r, g, b (0..1) to `rgb`.
//
// First uses the dominant vivid hue, then scans all pixels for small consistent colour details,
// then strengthens a weak real hue. Width enables neighbour checks without crossing image rows.
// A genuinely colourless picture retains its average; the UI falls back to its current theme.
void ComputeAccent(const std::vector<uint8_t>& bgra, float rgb[3], size_t width = 0);

}  // namespace cr
