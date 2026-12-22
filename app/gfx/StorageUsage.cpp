// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include <windows.h>
#include "gfx/StorageUsage.h"
#include "gfx/CoverOwnership.h"
#include "util/I18n.h"

#include <bit>

#include <format>

namespace cr {
StorageUsage ReadStorageUsage(const std::filesystem::path& root) {
  namespace fs = std::filesystem;
  StorageUsage usage;
  CoverDiskFlushClaims(root / Tr(L"cover-cache"));
  std::error_code ec;
  auto const space = fs::space(root, ec);
  if (!ec) usage.capacity = space.capacity;
  ec.clear();
  if (!fs::exists(root, ec)) {
    usage.complete = !ec;
    return usage;
  }
  for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied,
                                            ec), end;
       !ec && it != end; it.increment(ec)) {
    std::error_code error;
    auto const attributes = GetFileAttributesW(it->path().c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
      usage.complete = false;
      continue;
    }
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
      it.disable_recursion_pending();
      continue;
    }
    if (!it->is_regular_file(error)) continue;
    auto const size = it->file_size(error);
    if (error) {
      usage.complete = false;
      continue;
    }
    auto const relative = it->path().lexically_relative(root);
    size_t category = 2;
    if (!relative.empty() && *relative.begin() == Tr(L"cover-cache")) category = 0;
    else if (relative == L"library_cache.json" || relative == L"library_cache.json.tmp")
      category = 1;
    usage.bytes[category] += size;
    if (category == 0) {
      auto entry = it->path();
      if (entry.extension() == L".owners") entry.replace_extension();
      auto const owners = cover_detail::Owners(entry);
      auto const count = static_cast<uint64_t>(std::popcount(owners));
      auto remainder = size % count;
      for (size_t group = 0; group < 5; ++group) {
        if ((owners & (1u << group)) == 0) continue;
        usage.artwork[group] += size / count + (remainder > 0 ? 1 : 0);
        if (remainder > 0) --remainder;
      }
    }
  }
  usage.complete = usage.complete && !ec;
  return usage;
}
std::wstring StorageSize(uint64_t bytes) {
  static constexpr const wchar_t* units[] = {L"B", L"KiB", L"MiB", L"GiB", L"TiB"};
  double value = static_cast<double>(bytes);
  size_t unit = 0;
  while (value >= 1024 && unit < 4) {
    value /= 1024;
    ++unit;
  }
  return std::format(L"{:.1f} {}", value, units[unit]);
}
}  // namespace cr
