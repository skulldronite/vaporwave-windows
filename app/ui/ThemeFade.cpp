// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ThemeFade.h"

#include "gfx/LagLog.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>

namespace cr {

void ThemeFade::capture(const Gfx& gfx, TextEngine& text, Widget& root, Size size, float dpi) {
  m_bitmap.Reset();
  ID2D1DeviceContext* dc = gfx.dc();
  if (dc == nullptr || size.w < 1 || size.h < 1) return;
  float const scale = dpi / 96.0f;
  auto const pixels = D2D1::SizeU(static_cast<UINT32>(std::lround(size.w * scale)),
                                  static_cast<UINT32>(std::lround(size.h * scale)));
  ComPtr<ID2D1Bitmap1> bitmap;
  if (FAILED(dc->CreateBitmap(
          pixels, nullptr, 0,
          D2D1::BitmapProperties1(
              D2D1_BITMAP_OPTIONS_TARGET,
              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpi,
              dpi),
          &bitmap)))
    return;
  dc->SetTarget(bitmap.Get());
  dc->SetDpi(dpi, dpi);
  dc->BeginDraw();
  {
    Painter p(dc, &text);
    p.clear(Pal().bg);
    if (vw::CurrentLanguage().rtl) p.mirrorAcross(size.w);  // as the window itself is drawn
    root.paint(p);
  }
  dc->SetTransform(D2D1::Matrix3x2F::Identity());  // the capture's flip must not outlive it
  HRESULT const hr = dc->EndDraw();
  dc->SetTarget(nullptr);  // the next frame sets its own target again
  if (FAILED(hr)) return;
  m_bitmap = std::move(bitmap);
  m_alpha.set(1.0f);
  m_alpha.animateTo(0.0f, 260);
}

bool ThemeFade::paint(Painter& p, Size size) {
  if (m_bitmap == nullptr) return false;
  float const alpha = m_alpha.value();
  if (m_alpha.moving()) lag::Note("theme fade alpha {:.3f}", alpha);
  if (alpha <= 0.002f && !m_alpha.moving()) {
    m_bitmap.Reset();
    return false;
  }
  p.bitmap(m_bitmap.Get(), Rect{.x = 0, .y = 0, .w = size.w, .h = size.h}, alpha);
  return true;
}

}  // namespace cr
