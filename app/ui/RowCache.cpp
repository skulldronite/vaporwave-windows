// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/RowCache.h"

#include "gfx/LagLog.h"

#include <cmath>

namespace cr {

bool RowCache::capture(Painter& p, const Key& key, float scale, const Live& live) {
  lag::Span const span("one row picture", 8);
  ID2D1DeviceContext* const a = H()->gfx().aux();
  if (a == nullptr) return false;
  if (m_bmp == nullptr || m_have.w != key.w || m_have.h != key.h || m_have.gfx != key.gfx) {
    m_bmp.Reset();
    m_have = Key{};
    D2D1_BITMAP_PROPERTIES1 const bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96 * scale,
        96 * scale);
    if (FAILED(a->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(key.w), static_cast<UINT32>(key.h)),
                               nullptr, 0, &bp, &m_bmp)))
      return false;
  }
  a->SetTarget(m_bmp.Get());
  a->SetDpi(96 * scale, 96 * scale);
  // The context is shared by every cached picture and a Painter leaves its transform behind (an
  // icon scales it), so each capture starts from a clean one.
  a->SetTransform(D2D1::Matrix3x2F::Identity());
  a->BeginDraw();
  a->Clear(D2D1::ColorF(0, 0, 0, 0));
  {
    Painter q(a, &p.text());
    live(q);
  }
  HRESULT const hr = a->EndDraw();
  a->SetTransform(D2D1::Matrix3x2F::Identity());
  a->SetTarget(nullptr);
  if (FAILED(hr)) {
    m_bmp.Reset();
    m_have = Key{};
    return false;
  }
  m_have = key;
  return true;
}

void RowCache::paint(Painter& p, Size size, bool settled, const Live& live) {
  ID2D1DeviceContext* const dc = p.dc();
  D2D1_MATRIX_3X2_F origin;
  dc->GetTransform(&origin);
  bool const plain = origin.m11 == 1.0f && origin.m22 == 1.0f && origin.m12 == 0.0f &&
                     origin.m21 == 0.0f;  // only a move: a bitmap copy would not be exact
  if (!plain) {
    live(p);
    return;
  }
  float const scale = H()->scale();

  Key const key{.epoch = m_epoch,
                .gfx = H()->gfx().generation(),
                .palette = PaletteVersion(),
                .w = static_cast<int>(std::ceil(size.w * scale)),
                .h = static_cast<int>(std::ceil(size.h * scale))};
  bool drawn = false;
  if (settled && key.w > 0 && key.h > 0) {
    if (m_have == key) {
      drawn = true;
    } else if (m_seen == key) {  // the same two frames running: worth keeping a picture
      drawn = capture(p, key, scale, live);
    }
    m_seen = key;
  } else {
    m_seen = Key{};
  }
  if (drawn) {
    dc->DrawBitmap(m_bmp.Get(),
                   D2D1::RectF(0, 0, static_cast<float>(key.w) / scale,
                               static_cast<float>(key.h) / scale),
                   1.0f, D2D1_INTERPOLATION_MODE_LINEAR);
  } else {
    live(p);
  }
  dc->SetTransform(origin);
}

}  // namespace cr
