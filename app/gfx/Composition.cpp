// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/Composition.h"

#pragma comment(lib, "dcomp.lib")

namespace cr {

namespace {
// Does `a` ask for the same thing as `b`? A pulse's phase only matters when it (re)starts.
bool SameGlow(const GlowParams& a, const GlowParams& b) {
  return a.visible == b.visible && a.x == b.x && a.y == b.y && a.size == b.size && a.r == b.r &&
         a.g == b.g && a.b == b.b && a.opacity == b.opacity && a.pulse == b.pulse &&
         a.bias == b.bias && a.amplitude == b.amplitude && a.hz == b.hz;
}
}  // namespace

bool Composition::makeVisual(ComPtr<IDCompositionVisual2>& visual,
                             ComPtr<IDCompositionVisual3>* visual3) {
  if (FAILED(m_dev->CreateVisual(&visual))) return false;
  return visual3 == nullptr || SUCCEEDED(visual.As(visual3));
}

bool Composition::init(IDXGIDevice* device, HWND hwnd, IDXGISwapChain1* chain) {
  *this = Composition();
  if (FAILED(DCompositionCreateDevice3(device, IID_PPV_ARGS(&m_dev)))) return false;
  if (FAILED(m_dev->CreateTargetForHwnd(hwnd, TRUE, &m_target))) return false;
  if (!makeVisual(m_root, nullptr) || !makeVisual(m_chainVisual, nullptr) ||
      !makeVisual(m_bg, nullptr))
    return false;
  m_bg->SetBitmapInterpolationMode(DCOMPOSITION_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
  m_root->AddVisual(m_bg.Get(), TRUE, nullptr);
  IDCompositionVisual2* below = m_bg.Get();  // each visual goes explicitly above the one before
  for (Layer& layer : m_layers) {
    if (!makeVisual(layer.visual, &layer.visual3)) return false;
    layer.visual->SetBitmapInterpolationMode(DCOMPOSITION_BITMAP_INTERPOLATION_MODE_LINEAR);
    layer.visual3->SetVisible(FALSE);
    m_root->AddVisual(layer.visual.Get(), TRUE, below);
    below = layer.visual.Get();
  }
  m_chainVisual->SetContent(chain);
  m_root->AddVisual(m_chainVisual.Get(), TRUE, below);
  if (FAILED(m_target->SetRoot(m_root.Get())) || FAILED(m_dev->Commit())) return false;
  m_ready = true;
  return true;
}

void Composition::release() {
  *this = Composition();
}

void Composition::resize(UINT w, UINT h) {
  if (w == m_w && h == m_h) return;
  m_w = w;
  m_h = h;
  m_sizeDirty = true;
}

void Composition::setBackground(float r, float g, float b) {
  if (r == m_bgR && g == m_bgG && b == m_bgB) return;
  m_bgR = r;
  m_bgG = g;
  m_bgB = b;
  m_bgDirty = true;
}

void Composition::setGlow(int layer, const GlowParams& params, ID2D1Bitmap1* mask) {
  if (layer < 0 || layer >= kGlowLayers) return;
  Layer& l = m_layers[static_cast<size_t>(layer)];
  if (l.mask == mask && SameGlow(l.want, params)) return;
  l.want = params;
  l.mask = mask;
  l.dirty = true;
}

void Composition::hideGlow() {
  for (Layer& l : m_layers) {
    if (!l.want.visible) continue;
    l.want.visible = false;
    l.dirty = true;
  }
}

}  // namespace cr
