// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Composition: bringing the compositor up to date with what the UI asked for.
#include "gfx/Composition.h"

#include "util/Log.h"

namespace cr {

// Draws into a DirectComposition surface with the shared device context. `draw` works in the
// surface's own pixels (0,0 .. w,h).
bool Composition::paintSurface(IDCompositionSurface* surface, UINT w, UINT h,
                               ID2D1DeviceContext* dc, const std::function<void()>& draw) {
  RECT const area{
      .left = 0, .top = 0, .right = static_cast<LONG>(w), .bottom = static_cast<LONG>(h)};
  ComPtr<IDXGISurface> dxgi;
  POINT offset{};
  if (FAILED(surface->BeginDraw(&area, IID_PPV_ARGS(&dxgi), &offset))) return false;
  ComPtr<ID2D1Bitmap1> target;
  HRESULT hr = dc->CreateBitmapFromDxgiSurface(
      dxgi.Get(),
      D2D1::BitmapProperties1(
          D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
          D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96),
      &target);
  if (SUCCEEDED(hr)) {
    ComPtr<ID2D1Image> oldTarget;
    dc->GetTarget(&oldTarget);
    D2D1_MATRIX_3X2_F oldTransform{};
    dc->GetTransform(&oldTransform);
    float dpiX = 96, dpiY = 96;
    dc->GetDpi(&dpiX, &dpiY);
    D2D1_ANTIALIAS_MODE const oldAa = dc->GetAntialiasMode();
    dc->SetTarget(target.Get());
    dc->SetDpi(96, 96);
    dc->SetTransform(
        D2D1::Matrix3x2F::Translation(static_cast<float>(offset.x), static_cast<float>(offset.y)));
    dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);  // FillOpacityMask needs it
    dc->BeginDraw();
    dc->PushAxisAlignedClip(D2D1::RectF(0, 0, static_cast<float>(w), static_cast<float>(h)),
                            D2D1_ANTIALIAS_MODE_ALIASED);
    draw();
    dc->PopAxisAlignedClip();
    hr = dc->EndDraw();
    dc->SetAntialiasMode(oldAa);
    dc->SetDpi(dpiX, dpiY);
    dc->SetTransform(oldTransform);
    dc->SetTarget(oldTarget.Get());
  }
  surface->EndDraw();
  if (FAILED(hr))
    vw::Log("composition: drawing a surface failed (0x{:08X})", static_cast<unsigned>(hr));
  return SUCCEEDED(hr);
}

bool Composition::applyBackground(ID2D1DeviceContext* dc) {
  bool changed = false;
  if (m_bgDirty) {
    if (m_bgSurface == nullptr &&
        FAILED(m_dev->CreateSurface(1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED,
                                    &m_bgSurface)))
      return false;
    m_bgDirty = false;
    if (paintSurface(m_bgSurface.Get(), 1, 1, dc,
                     [&] { dc->Clear(D2D1::ColorF(m_bgR, m_bgG, m_bgB, 1)); }))
      m_bg->SetContent(m_bgSurface.Get());
    changed = true;
  }
  if (m_sizeDirty) {  // the one-pixel background is stretched over the whole window
    m_sizeDirty = false;
    m_bg->SetTransform(D2D1::Matrix3x2F::Scale(static_cast<float>(m_w), static_cast<float>(m_h)));
    changed = true;
  }
  return changed;
}

bool Composition::drawGlow(Layer& layer, ID2D1DeviceContext* dc) {
  D2D1_SIZE_U const px = layer.mask->GetPixelSize();
  if (layer.surface == nullptr) {
    if (FAILED(m_dev->CreateSurface(px.width, px.height, DXGI_FORMAT_B8G8R8A8_UNORM,
                                    DXGI_ALPHA_MODE_PREMULTIPLIED, &layer.surface)))
      return false;
    layer.maskPx = px.width;
    layer.visual->SetContent(layer.surface.Get());
  }
  ID2D1Bitmap1* const mask = layer.mask;
  GlowParams const& want = layer.want;
  bool const ok = paintSurface(layer.surface.Get(), px.width, px.height, dc, [&] {
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    ComPtr<ID2D1SolidColorBrush> brush;
    if (FAILED(dc->CreateSolidColorBrush(D2D1::ColorF(want.r, want.g, want.b, 1), &brush))) return;
    D2D1_RECT_F const dst =
        D2D1::RectF(0, 0, static_cast<float>(px.width), static_cast<float>(px.height));
    dc->FillOpacityMask(mask, brush.Get(), &dst, nullptr);
  });
  if (ok) {
    layer.drawnMask = mask;
    layer.drawnR = want.r;
    layer.drawnG = want.g;
    layer.drawnB = want.b;
  }
  return ok;
}

// A pulse is an animation the compositor runs on its own; it is rebuilt only when its shape
// changes.
void Composition::applyOpacity(Layer& layer) {
  GlowParams const& want = layer.want;
  if (want.pulse) {
    GlowParams const& have = layer.have;
    if (layer.animating && have.pulse && have.bias == want.bias &&
        have.amplitude == want.amplitude && have.hz == want.hz)
      return;
    ComPtr<IDCompositionAnimation> anim;
    if (SUCCEEDED(m_dev->CreateAnimation(&anim)) &&
        SUCCEEDED(anim->AddSinusoidal(0, want.bias, want.amplitude, want.hz, want.phase)) &&
        SUCCEEDED(layer.visual3->SetOpacity(anim.Get()))) {
      layer.animating = true;
      return;
    }
  }
  layer.visual3->SetOpacity(want.pulse ? want.bias : want.opacity);
  layer.animating = false;
}

bool Composition::applyLayer(Layer& layer, ID2D1DeviceContext* dc) {
  if (!layer.dirty) return false;
  layer.dirty = false;
  GlowParams const& want = layer.want;
  if (want.visible && layer.mask != nullptr) {
    bool const stale = layer.drawnMask != layer.mask || layer.drawnR != want.r ||
                       layer.drawnG != want.g || layer.drawnB != want.b;
    if (stale && !drawGlow(layer, dc)) return false;
    float const s = want.size / static_cast<float>(layer.maskPx);
    layer.visual->SetTransform(D2D1::Matrix3x2F::Scale(s, s) *
                               D2D1::Matrix3x2F::Translation(want.x, want.y));
    applyOpacity(layer);
    layer.visual3->SetVisible(TRUE);
  } else {
    layer.visual3->SetVisible(FALSE);
    layer.visual3->SetOpacity(0.0f);
    layer.animating = false;
  }
  layer.have = want;
  return true;
}

bool Composition::apply(ID2D1DeviceContext* dc, IDXGISwapChain1* readyChain) {
  if (!m_ready || dc == nullptr) return false;
  bool changed = applyBackground(dc);
  for (Layer& layer : m_layers)
    changed = applyLayer(layer, dc) || changed;
  if (readyChain != nullptr) {
    if (FAILED(m_chainVisual->SetContent(readyChain))) return false;
    changed = true;
  }
  return !changed || SUCCEEDED(m_dev->Commit());
}

}  // namespace cr
