// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/DefaultArt.h"
#include "ui/MatIcons.h"
#include "ui/NowPlayingInternal.h"
#include "ui/TrackList.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cr {

using namespace now_playing_detail;

ComPtr<ID2D1Bitmap1> now_playing_detail::MakeMask(Gfx const& g, float blur, float size) {
  ID2D1DeviceContext* dc = g.dc();
  const UINT M = static_cast<UINT>(size);
  auto const props = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_TARGET,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  ComPtr<ID2D1Bitmap1> src, dst;
  if (FAILED(dc->CreateBitmap(D2D1::SizeU(M, M), nullptr, 0, props, &src)) ||
      FAILED(dc->CreateBitmap(D2D1::SizeU(M, M), nullptr, 0, props, &dst)))
    return nullptr;
  ComPtr<ID2D1Image> old;
  dc->GetTarget(&old);
  D2D1_MATRIX_3X2_F transform{};
  dc->GetTransform(&transform);
  float dpiX = 96, dpiY = 96;
  dc->GetDpi(&dpiX, &dpiY);
  dc->SetDpi(96, 96);
  dc->SetTransform(D2D1::Matrix3x2F::Identity());
  ComPtr<ID2D1SolidColorBrush> white;
  HRESULT hr = dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);
  if (FAILED(hr)) {
    dc->SetDpi(dpiX, dpiY);
    dc->SetTransform(transform);
    return nullptr;
  }
  const float a = (size - GlowMasks::kCover) / 2, b = a + GlowMasks::kCover;
  dc->SetTarget(src.Get());
  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0, 0, 0, 0));
  dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(a, a, b, b), 19, 19), white.Get());
  hr = dc->EndDraw();
  ComPtr<ID2D1Effect> fx;
  if (SUCCEEDED(hr)) hr = dc->CreateEffect(CLSID_D2D1GaussianBlur, &fx);
  if (FAILED(hr)) {
    dc->SetTarget(old.Get());
    dc->SetDpi(dpiX, dpiY);
    dc->SetTransform(transform);
    return nullptr;
  }
  fx->SetInput(0, src.Get());
  fx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, blur);
  dc->SetTarget(dst.Get());
  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0, 0, 0, 0));
  dc->DrawImage(fx.Get());
  hr = dc->EndDraw();
  dc->SetTarget(old.Get());
  dc->SetDpi(dpiX, dpiY);
  dc->SetTransform(transform);
  return SUCCEEDED(hr) ? dst : nullptr;
}

void NowPlayingView::Impl::ensureGlow() {
  const Gfx& g = H()->gfx();
  if ((glow.wide != nullptr) && (glow.tight != nullptr) && glow.gen == g.generation()) return;
  glow.gen = g.generation();
  glow.wide = MakeMask(g, GlowMasks::kWideBlur, GlowMasks::kWideSize);
  glow.tight = MakeMask(g, GlowMasks::kTightBlur, GlowMasks::kTightSize);
}

// The glow breathes with a 2.8 s period: opacity = base + swing * amp * (0.5 - 0.5 * cos(phase)).
// The compositor runs it as bias + amplitude * sin(...), so a settled pulse costs us no frames.
void NowPlayingView::Impl::showGlow(Color acc, float amp, float light) const {
  constexpr double kPeriodSeconds = 2.8;
  float const scale = H()->scale();
  Rect const cb = cover->bounds();
  float const unit = cb.w / GlowMasks::kCover * scale;  // pixels per mask unit
  Point const centre = cover->toWindow(Point{.x = cb.w / 2, .y = cb.h / 2});
  float centreX = centre.x * scale;
  if (vw::CurrentLanguage().rtl) {  // the window is drawn mirrored
    RECT client{};
    GetClientRect(H()->hwnd(), &client);
    centreX = static_cast<float>(client.right) - centreX;
  }
  float const fade = 0.3f + 0.7f * slide.value();
  double const degrees = std::fmod(FrameTimeMs() * 0.001 / kPeriodSeconds * 360.0, 360.0);
  float const k = 0.5f - 0.5f * std::cos(static_cast<float>(degrees * std::numbers::pi / 180.0));
  struct Layer {
    ID2D1Bitmap1* mask;
    float size, base, swing;
  };
  int index = 0;
  for (Layer const& layer :
       {Layer{.mask = glow.wide.Get(), .size = GlowMasks::kWideSize, .base = 0.34f, .swing = 0.38f},
        Layer{.mask = glow.tight.Get(),
              .size = GlowMasks::kTightSize,
              .base = 0.38f,
              .swing = 0.24f}}) {
    float const full = layer.size * unit;  // this layer's side, in pixels
    GlowParams g;
    g.visible = true;
    g.x = centreX - full / 2;
    g.y = centre.y * scale - full / 2;
    g.size = full;
    g.r = acc.r;
    g.g = acc.g;
    g.b = acc.b;
    g.pulse = amp > 0.001f && !glowPlay.moving();
    if (!g.pulse) g.opacity = std::min(1.0f, (layer.base + layer.swing * amp * k) * light) * fade;
    g.bias = fade * light * (layer.base + layer.swing * amp * 0.5f);
    g.amplitude = fade * light * layer.swing * amp * 0.5f;
    g.hz = static_cast<float>(1.0 / kPeriodSeconds);
    g.phase = static_cast<float>(degrees - 90.0);  // 0.5 - 0.5 cos(x) == 0.5 + 0.5 sin(x - 90)
    H()->gfx().comp().setGlow(index++, g, layer.mask);
  }
}

}  // namespace cr
