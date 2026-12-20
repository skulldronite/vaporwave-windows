// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/WindowIcons.h"

#include "IconResources.h"
#include "util/Log.h"

#include <vector>

namespace cr {
namespace {
struct IconEntry {
  HINSTANCE instance;
  int resource, width, height;
  HICON icon;
};
struct IconCache {
  std::vector<IconEntry> entries;
  ~IconCache() {
    for (auto const& entry : entries) DestroyIcon(entry.icon);
  }
  HICON load(HINSTANCE instance, int resource, int width, int height) {
    for (auto const& entry : entries)
      if (entry.instance == instance && entry.resource == resource &&
          entry.width == width && entry.height == height) return entry.icon;
    // LR_SHARED can return the first cached size instead of the requested DPI size.
    auto icon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(resource), IMAGE_ICON,
                                            width, height, 0));
    if (icon != nullptr) entries.push_back({instance, resource, width, height, icon});
    return icon;
  }
};
}  // namespace

void ApplyWindowIcons(HWND window, bool dark) {
  if (window == nullptr) return;
  auto const instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
  UINT const dpi = GetDpiForWindow(window);
  int const resource = dark ? VW_ICON_DARK : VW_ICON_LIGHT;
  thread_local IconCache cache;
  auto const load = [&](int widthMetric, int heightMetric) {
    return cache.load(instance, resource, GetSystemMetricsForDpi(widthMetric, dpi),
                      GetSystemMetricsForDpi(heightMetric, dpi));
  };
  HICON const large = load(SM_CXICON, SM_CYICON);
  HICON const smallIcon = load(SM_CXSMICON, SM_CYSMICON);
  if (large == nullptr || smallIcon == nullptr) {
    vw::Log("window: theme icon resource {} could not be loaded", resource);
    return;  // Keep the previous working icon if resources are unavailable.
  }
  SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(large));
  SendMessageW(window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
}
}  // namespace cr
