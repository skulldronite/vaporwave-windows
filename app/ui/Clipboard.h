// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <string>

namespace cr {
// Copies UTF-16 text, transferring allocation ownership only when Windows accepts it.
bool CopyTextToClipboard(const std::wstring& text);
}  // namespace cr
