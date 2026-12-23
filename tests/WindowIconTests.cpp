// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "IconResources.h"
#include "TestSupport.h"
#include "core/App.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <vector>

namespace vw::tests {
namespace {
std::vector<unsigned char> IconPixels(HICON icon) {
  ICONINFO info{};
  Check(GetIconInfo(icon, &info) != 0, "read icon bitmap");
  BITMAP bitmap{};
  GetObjectW(info.hbmColor, sizeof(bitmap), &bitmap);
  BITMAPINFO dib{};
  dib.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  dib.bmiHeader.biWidth = bitmap.bmWidth;
  dib.bmiHeader.biHeight = -bitmap.bmHeight;
  dib.bmiHeader.biPlanes = 1;
  dib.bmiHeader.biBitCount = 32;
  std::vector<unsigned char> pixels(static_cast<size_t>(bitmap.bmWidth * bitmap.bmHeight) * 4);
  auto* const dc = GetDC(nullptr);
  int const rows = GetDIBits(dc, info.hbmColor, 0, static_cast<UINT>(bitmap.bmHeight),
                             pixels.data(), &dib, DIB_RGB_COLORS);
  ReleaseDC(nullptr, dc);
  DeleteObject(info.hbmColor);
  DeleteObject(info.hbmMask);
  Check(rows == bitmap.bmHeight, "read all icon pixels");
  return pixels;
}

void CheckIcons(cr::Window const& window, bool dark) {
  auto* const instance = GetModuleHandleW(nullptr);
  UINT const dpi = GetDpiForWindow(window.hwnd());
  for (bool const smallIcon : {false, true}) {
    int const width = GetSystemMetricsForDpi(smallIcon ? SM_CXSMICON : SM_CXICON, dpi);
    int const height = GetSystemMetricsForDpi(smallIcon ? SM_CYSMICON : SM_CYICON, dpi);
    auto* const expected = static_cast<HICON>(
        LoadImageW(instance, MAKEINTRESOURCEW(dark ? VW_ICON_DARK : VW_ICON_LIGHT), IMAGE_ICON,
                   width, height, 0));
    auto* const actual = reinterpret_cast<HICON>(
        SendMessageW(window.hwnd(), WM_GETICON, smallIcon ? ICON_SMALL : ICON_BIG, 0));
    Check(expected != nullptr && actual != nullptr, "native theme icons loaded");
    auto const expectedPixels = IconPixels(expected);
    DestroyIcon(expected);
    Check(IconPixels(actual) == expectedPixels, "native window uses effective theme artwork");
    ICONINFO info{};
    Check(GetIconInfo(actual, &info) != 0, "theme icon is valid");
    BITMAP bitmap{};
    GetObjectW(info.hbmColor, sizeof(bitmap), &bitmap);
    if (info.hbmColor != nullptr) DeleteObject(info.hbmColor);
    if (info.hbmMask != nullptr) DeleteObject(info.hbmMask);
    Check(bitmap.bmWidth == width && bitmap.bmHeight == height, "theme icon matches DPI metrics");
  }
}
}  // namespace

void WindowIconChecks() {
  ComApartment const apartment(COINIT_APARTMENTTHREADED);
  Check(apartment.ok(), "theme icon apartment");
  Controller controller;
  cr::SetController(&controller);
  {
    cr::Window window;
    cr::WindowOptions options;
    options.hidden = true;
    options.warp = true;
    controller.user.settings.appearance = 1;
    Check(window.create(GetModuleHandleW(nullptr), options), "light startup window");
    CheckIcons(window, cr::Pal().dark);
    auto const* const light =
        reinterpret_cast<HICON>(SendMessageW(window.hwnd(), WM_GETICON, ICON_BIG, 0));
    for (int const appearance : {2, 1, 2, 0, 1}) {
      controller.user.settings.appearance = appearance;
      window.applyTheme();
      CheckIcons(window, cr::Pal().dark);
    }
    Check(light == reinterpret_cast<HICON>(SendMessageW(window.hwnd(), WM_GETICON, ICON_BIG, 0)),
          "returning to light reuses its cached resource");
  }
  {
    cr::Window window;
    cr::WindowOptions options;
    options.hidden = true;
    options.warp = true;
    options.theme = 2;
    Check(window.create(GetModuleHandleW(nullptr), options), "dark startup override window");
    CheckIcons(window, cr::Pal().dark);
  }
  cr::SetController(nullptr);
}
}  // namespace vw::tests
