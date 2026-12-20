// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "gfx/CoverDiskCache.h"

namespace cr::cover_detail {
void Claim(const std::filesystem::path& entry, CoverUse use, const std::string& memoryKey);
void Stamp(const std::filesystem::path& entry, bool fresh);
void Flush(const std::filesystem::path& dir);
uint8_t Owners(const std::filesystem::path& entry);
bool ClearCategory(const std::filesystem::path& dir, CoverUse use);
void Forget(const std::filesystem::path& dir);
void RemoveOwnerFile(const std::filesystem::path& entry);
}  // namespace cr::cover_detail
