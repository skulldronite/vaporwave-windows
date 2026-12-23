// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <array>
#include <cstdint>
namespace vw {
// Combined filter response, not merely the largest individual slider boost.
float EqHeadroomGain(const std::array<float, 10>& gains, uint32_t rate);
}  // namespace vw
