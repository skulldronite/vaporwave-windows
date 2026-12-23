// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <windows.h>

#include <utility>

namespace cr {
// The selected range of a Windows edit control: {first, last}.
[[nodiscard]] inline std::pair<DWORD, DWORD> EditSelection(HWND edit) {
  DWORD first = 0, last = 0;
  SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&first), reinterpret_cast<LPARAM>(&last));
  return {first, last};
}
}  // namespace cr
