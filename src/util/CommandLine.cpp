// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "util/CommandLine.h"

#include <windows.h>
#include <shellapi.h>

#include <memory>
#include <system_error>

namespace vw {

std::vector<std::wstring> CommandLineArgs() {
  int count = 0;
  wchar_t** values = CommandLineToArgvW(GetCommandLineW(), &count);
  if (values == nullptr)
    throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                            "CommandLineToArgvW");
  // CommandLineToArgvW returns one LocalAlloc block containing both the pointers and their string
  // storage.
  const std::unique_ptr<void, decltype(&LocalFree)> allocation(static_cast<void*>(values),
                                                               &LocalFree);
  std::vector<std::wstring> result;
  result.reserve(static_cast<size_t>(count));
  for (int i = 0; i < count; ++i)
    result.emplace_back(values[i]);
  return result;
}

}  // namespace vw
