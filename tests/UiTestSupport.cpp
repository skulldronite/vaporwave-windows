// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "UiTestSupport.h"

#include "ui/FirstFound.h"

#include <cstddef>

namespace vw::tests {
using namespace cr;
using Microsoft::WRL::ComPtr;

UiSession::UiSession() {
  Check(apartment.ok(), "interface test apartment");
  SetController(&controller);
  WindowOptions options;
  options.hidden = options.warp = true;
  Check(window.create(GetModuleHandleW(nullptr), options), "interface test window");
}

UiSession::~UiSession() {
  Animator::I().setFrameTime(time);
  if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
  SetController(nullptr);
}

Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  return cr::FirstFound(root.children(), [&](auto const& child) { return Named(*child, name); });
}
std::vector<unsigned char> ReadPixels(ID2D1DeviceContext* dc, ID2D1Bitmap1* source) {
  auto const size = source->GetPixelSize();
  ComPtr<ID2D1Bitmap1> read;
  auto const props = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(size, nullptr, 0, props, &read)), "readback bitmap");
  Check(SUCCEEDED(read->CopyFromBitmap(nullptr, source, nullptr)), "copy rendered pixels");
  D2D1_MAPPED_RECT map{};
  Check(SUCCEEDED(read->Map(D2D1_MAP_OPTIONS_READ, &map)), "map rendered pixels");
  std::vector<unsigned char> pixels;
  for (UINT y = 0; y < size.height; ++y)
    pixels.insert(
        pixels.end(), map.bits + static_cast<size_t>(y * map.pitch),
        map.bits + static_cast<size_t>(y * map.pitch) + static_cast<size_t>(size.width * 4));
  Check(SUCCEEDED(read->Unmap()), "unmap rendered pixels");
  return pixels;
}

std::vector<unsigned char> Render(UiSession& session, Widget& button, UINT width, UINT height) {
  auto* dc = session.window.gfx().dc();
  ComPtr<ID2D1Bitmap1> target;
  auto const props = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_TARGET,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0, props, &target)),
        "icon target");
  dc->SetTarget(target.Get());
  dc->SetDpi(96, 96);
  dc->SetTransform(D2D1::Matrix3x2F::Identity());
  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0, 0, 0, 0));
  Painter painter(dc, &session.window.text());
  button.paint(painter);
  Check(SUCCEEDED(dc->EndDraw()), "animated vector icon renders");
  dc->SetTarget(nullptr);
  return ReadPixels(dc, target.Get());
}

}  // namespace vw::tests
