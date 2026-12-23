// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A hidden window with a controller, and reading back what a widget paints.
#include "TestSupport.h"
#include "core/App.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <string_view>
#include <vector>

namespace vw::tests {

class UiSession {
 public:
  UiSession();
  ~UiSession();
  UiSession(const UiSession&) = delete;
  UiSession& operator=(const UiSession&) = delete;
  UiSession(UiSession&&) = delete;
  UiSession& operator=(UiSession&&) = delete;
  double const time = cr::FrameTimeMs();
  ComApartment apartment{COINIT_APARTMENTTHREADED};
  Controller controller;
  cr::Window window;
};

cr::Widget* Named(cr::Widget& root, std::wstring_view name);
std::vector<unsigned char> ReadPixels(ID2D1DeviceContext* dc, ID2D1Bitmap1* source);
std::vector<unsigned char> Render(UiSession& session, cr::Widget& button, UINT width = 400,
                                  UINT height = 80);

}  // namespace vw::tests
