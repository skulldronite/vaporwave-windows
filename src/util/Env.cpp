// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "util/Env.h"

#include <windows.h>

namespace vw {

std::optional<std::wstring> GetEnvVar(const wchar_t* name) {
  // The size can change between the two calls if another thread sets the variable, so retry until
  // it fits.
  std::wstring value;
  DWORD capacity = 0;
  for (;;) {
    SetLastError(ERROR_SUCCESS);
    const DWORD needed =
        GetEnvironmentVariableW(name, value.empty() ? nullptr : value.data(), capacity);
    if (needed == 0) {
      if (GetLastError() == ERROR_ENVVAR_NOT_FOUND) return std::nullopt;
      return std::wstring{};  // set, but empty
    }
    if (needed < capacity) {  // fitted: `needed` is the length without the terminator
      value.resize(needed);
      return value;
    }
    capacity = needed;  // too small: `needed` includes the terminator
    value.assign(capacity, L'\0');
  }
}

bool HasEnvVar(const wchar_t* name) {
  return GetEnvVar(name).has_value();
}

}  // namespace vw
