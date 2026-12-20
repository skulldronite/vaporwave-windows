// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// C stdio files with ownership: a FILE* that closes itself, opened from a wide (UTF-16) path so
// every Windows file name works, including ones outside the current code page.
#include "util/Owner.h"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

namespace vw {

struct FileCloser {
  void operator()(gsl::owner<std::FILE*> file) const noexcept;
};

// Owns an open FILE*; closes it when it goes out of scope.
using UniqueFile = std::unique_ptr<std::FILE, FileCloser>;

// Result of OpenFile: the file, or an empty pointer and the C runtime error code (errno value)
// explaining why.
struct OpenedFile {
  UniqueFile file;
  int error = 0;
};

// Opens `path` with an fopen-style mode ("rb", "wb", "a" ...), shared for reading and writing like
// plain fopen. Does not log, so the log itself can use it.
[[nodiscard]] OpenedFile OpenFile(const std::filesystem::path& path, const wchar_t* mode);

// The C runtime's message for an errno value, e.g. "No such file or directory".
[[nodiscard]] std::string ErrnoMessage(int error);

}  // namespace vw
