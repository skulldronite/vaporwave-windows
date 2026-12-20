// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include <string>
#include <vector>

namespace vw {

// Parses the process command line with Windows quoting rules. The returned strings own their
// storage.
[[nodiscard]] std::vector<std::wstring> CommandLineArgs();

}  // namespace vw
