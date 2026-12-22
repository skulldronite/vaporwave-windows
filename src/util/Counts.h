// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The counted phrases the app shows in many places ("1 song", "2 songs"), in the language in use.
#include "util/I18n.h"

#include <string>

namespace vw {

[[nodiscard]] inline std::string SongCount(size_t n) {
  return TrN(static_cast<long long>(n), "{} song", "{} songs");
}
[[nodiscard]] inline std::wstring SongCountW(size_t n) {
  return TrN(static_cast<long long>(n), L"{} song", L"{} songs");
}
[[nodiscard]] inline std::string AlbumCount(size_t n) {
  return TrN(static_cast<long long>(n), "{} album", "{} albums");
}

}  // namespace vw

namespace cr {
using vw::AlbumCount;
using vw::SongCount;
using vw::SongCountW;
}  // namespace cr
