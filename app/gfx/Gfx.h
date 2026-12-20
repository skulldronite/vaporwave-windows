// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The graphics device: Direct3D 11 + a flip-model swap chain that waits on the display (so frames
// are paced by the monitor's refresh rate, like a game) + Direct2D for drawing + DirectWrite for
// text + WIC for image decoding. The swap chain is shown through DirectComposition, which also
// holds the layers behind it (see Composition.h). Everything is used from the UI thread only.
#include "gfx/Composition.h"

#include <windows.h>
#include <d2d1_3.h>
#include <d3d11_1.h>
#include <dwrite_3.h>
#include <dxgi1_3.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <chrono>
#include <cstdint>
#include <deque>

namespace cr {

using Microsoft::WRL::ComPtr;

class Gfx {
 public:
  ~Gfx();
  Gfx() = default;
  Gfx(const Gfx&) = delete;
  Gfx& operator=(const Gfx&) = delete;
  Gfx(Gfx&&) = delete;
  Gfx& operator=(Gfx&&) = delete;

  bool init(HWND hwnd, bool forceSoftware = false);
  void resize(UINT w, UINT h);  // after the window's client size changed
  bool begin(float dpi);        // starts a frame (false: nothing to draw into)
  bool end();                   // finishes the frame and presents it
  bool recoverDevice();  // shared production recovery path; callable by owned device-loss tests

  [[nodiscard]] HANDLE frameWaitable() const {
    return m_waitable;
  }  // signalled when the display is ready for the next frame
  [[nodiscard]] ID2D1DeviceContext* dc() const { return m_dc.Get(); }
  // the layers Windows composes behind the swap chain (background and glow)
  [[nodiscard]] Composition& comp() { return m_comp; }
  // a second drawing context on the same device, for rendering pictures into bitmaps while a frame
  // is being drawn (bitmaps and brushes are shared between the two). nullptr without a device.
  [[nodiscard]] ID2D1DeviceContext* aux();
  [[nodiscard]] ID2D1Factory1* d2d() const { return m_d2d.Get(); }
  [[nodiscard]] IDWriteFactory5* dw() const { return m_dw.Get(); }
  // goes up whenever the device had to be recreated; anything cached from the device (bitmaps,
  // brushes) must be rebuilt
  [[nodiscard]] uint32_t generation() const { return m_generation; }
  [[nodiscard]] bool software() const {
    return m_software;
  }  // running on the CPU renderer (no usable GPU)
  [[nodiscard]] bool resizePending() const { return m_sc.Get() != m_displayedChain.Get(); }
  [[nodiscard]] UINT width() const { return m_w; }
  [[nodiscard]] UINT height() const { return m_h; }

 private:
  bool createDevice(bool warp);
  bool createSwapChain(bool attach = true);
  void release();
  void trackGpu();  // remembers the frame just sent, to know how far the GPU is behind
  void pollGpu();   // forgets frames the GPU has finished
 public:
  // True while the GPU still has kMaxFramesInFlight frames to finish: drawing another now would
  // only queue a picture that is out of date by the time it shows (input feels late).
  [[nodiscard]] bool gpuBusy();
  // Waits (at most maxMs) until the GPU has caught up; for places that must draw right now.
  void waitForGpu(int maxMs);
  static constexpr size_t kMaxFramesInFlight = 2;
 private:

  HWND m_hwnd = nullptr;
  ComPtr<ID3D11Device> m_dev;
  ComPtr<ID3D11DeviceContext> m_ctx;
  ComPtr<ID2D1Factory1> m_d2d;
  ComPtr<ID2D1Device> m_d2dDev;
  ComPtr<ID2D1DeviceContext> m_dc;
  ComPtr<ID2D1DeviceContext> m_aux;
  ComPtr<IDXGISwapChain1> m_sc, m_displayedChain;
  Composition m_comp;
  ComPtr<ID2D1Bitmap1> m_target;
  ComPtr<IDWriteFactory5> m_dw;
  ComPtr<IWICImagingFactory> m_wic;
  HANDLE m_waitable = nullptr;
  UINT m_w = 0, m_h = 0;
  uint32_t m_generation = 1;
  bool m_software = false;
  bool m_inFrame = false;
  struct GpuFrame {
    ComPtr<ID3D11Query> done;  // signalled once the GPU has finished the frame's work
    std::chrono::steady_clock::time_point issued;
  };
  std::deque<GpuFrame> m_gpuFrames;
  std::chrono::steady_clock::time_point m_gpuLogged{};
};

}  // namespace cr
