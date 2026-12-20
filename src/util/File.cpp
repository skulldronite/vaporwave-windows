// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "util/File.h"

#include <share.h>

#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

namespace vw {

void FileCloser::operator()(gsl::owner<std::FILE*> file) const noexcept {
  if (file != nullptr) static_cast<void>(std::fclose(file));
}

OpenedFile OpenFile(const std::filesystem::path& path, const wchar_t* mode) {
  // Shared like plain fopen (_SH_DENYNO): other programs may read or write the file while it is
  // open, so the log can be followed while the app runs and a song being read does not lock out
  // other players. _wfopen_s would deny all sharing for a file opened for writing.
  errno = 0;
  std::FILE* file = _wfsopen(path.c_str(), mode, _SH_DENYNO);
  if (file == nullptr) {
    const int error = errno;
    return OpenedFile{.file = UniqueFile{}, .error = error != 0 ? error : EINVAL};
  }
  return OpenedFile{.file = UniqueFile{file}, .error = 0};
}

std::string ErrnoMessage(int error) {
  std::array<char, 256> text{};
  if (strerror_s(text.data(), text.size(), error) != 0) return "error " + std::to_string(error);
  return std::string{text.data()};
}

}  // namespace vw
