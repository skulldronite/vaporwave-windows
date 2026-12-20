// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Environment variables, read through the Win32 API (thread-safe, any length, full Unicode).
#include <optional>
#include <string>

namespace vw {

// The value of the environment variable `name`, or nothing when it is not set.
// A variable that is set to an empty string returns an empty string.
[[nodiscard]] std::optional<std::wstring> GetEnvVar(const wchar_t* name);

// True when the environment variable `name` is set (to any value, empty included).
[[nodiscard]] bool HasEnvVar(const wchar_t* name);

}  // namespace vw
