// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace vw::tests {

using Bytes = std::vector<uint8_t>;
void AppendLe32(Bytes& bytes, uint32_t value);
void AppendBe32(Bytes& bytes, uint32_t value);
void AppendText(Bytes& bytes, std::string_view text);
Bytes MakeWave(double seconds = 1.0, uint32_t rate = 48000);
std::filesystem::path WriteWave(std::string_view name, double seconds = 1.0);

}  // namespace vw::tests
