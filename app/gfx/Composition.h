// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Windows' own compositor (DirectComposition) puts the window together from layers: a solid
// background, the Now Playing glow (two layers) and, on top, our swap chain. The glow's pulse is an
// animation the compositor runs by itself, so a playing song costs the app no frames for it.
// Everything is used from the UI thread only.
#include <windows.h>
#include <d2d1_3.h>
#include <dcomp.h>
#include <dxgi1_3.h>
#include <wrl/client.h>

#include <array>
#include <functional>

namespace cr {

using Microsoft::WRL::ComPtr;

// One glow: a blurred mask tinted with a colour, laid over a square of the window.
struct GlowParams {
  bool visible = false;
  float x = 0, y = 0, size = 0;  // the square the mask covers, in window pixels
  float r = 0, g = 0, b = 0;     // tint
  float opacity = 0;             // used while not pulsing
  bool pulse = false;            // opacity runs bias + amplitude * sin(360 * hz * t + phase)
  float bias = 0, amplitude = 0, hz = 0, phase = 0;  // phase in degrees
};

class Composition {
 public:
  static constexpr int kGlowLayers = 2;

  bool init(IDXGIDevice* device, HWND hwnd, IDXGISwapChain1* chain);
  void release();
  void resize(UINT w, UINT h);
  void setBackground(float r, float g, float b);
  // Asks for a glow layer; nothing happens until apply(). `mask` is the blurred shape
  // (premultiplied alpha); it must stay alive until the layer is hidden or replaced.
  void setGlow(int layer, const GlowParams& params, ID2D1Bitmap1* mask);
  void hideGlow();
  // Brings the compositor up to date with what was asked for. Call between frames (not while the
  // device context is drawing).
  bool apply(ID2D1DeviceContext* dc, IDXGISwapChain1* readyChain = nullptr);

 private:
  struct Layer {
    ComPtr<IDCompositionVisual2> visual;
    ComPtr<IDCompositionVisual3> visual3;
    ComPtr<IDCompositionSurface> surface;
    GlowParams want, have;
    ID2D1Bitmap1* mask = nullptr;       // wanted
    ID2D1Bitmap1* drawnMask = nullptr;  // what the surface shows
    float drawnR = -1, drawnG = -1, drawnB = -1;
    UINT maskPx = 0;  // the surface's side in pixels
    bool dirty = true;
    bool animating = false;  // an animation, not a fixed value, drives the opacity
  };

  bool makeVisual(ComPtr<IDCompositionVisual2>& visual, ComPtr<IDCompositionVisual3>* visual3);
  static bool paintSurface(IDCompositionSurface* surface, UINT w, UINT h, ID2D1DeviceContext* dc,
                           const std::function<void()>& draw);
  bool applyBackground(ID2D1DeviceContext* dc);
  bool applyLayer(Layer& layer, ID2D1DeviceContext* dc);
  bool drawGlow(Layer& layer, ID2D1DeviceContext* dc);
  void applyOpacity(Layer& layer);

  ComPtr<IDCompositionDesktopDevice> m_dev;
  ComPtr<IDCompositionTarget> m_target;
  ComPtr<IDCompositionVisual2> m_root, m_chainVisual, m_bg;
  ComPtr<IDCompositionSurface> m_bgSurface;
  std::array<Layer, kGlowLayers> m_layers;
  float m_bgR = 0, m_bgG = 0, m_bgB = 0;
  bool m_bgDirty = true;
  UINT m_w = 1, m_h = 1;
  bool m_sizeDirty = true;
  bool m_ready = false;
};

}  // namespace cr
