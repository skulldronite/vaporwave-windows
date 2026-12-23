// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/Gfx.h"
#include "gfx/WindowTrace.h"
#include "util/Log.h"

namespace cr {

bool Gfx::createSwapChain(bool attach) {
  ComPtr<IDXGIDevice1> dxgi;
  if (FAILED(m_dev.As(&dxgi))) return false;
  ComPtr<IDXGIAdapter> adapter;
  if (FAILED(dxgi->GetAdapter(&adapter))) return false;
  ComPtr<IDXGIFactory2> factory;
  if (FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) return false;
  DXGI_SWAP_CHAIN_DESC1 desc{};
  desc.Width = m_w;
  desc.Height = m_h;
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.BufferCount = 2;
  desc.Scaling = DXGI_SCALING_STRETCH;
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
  desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
  ComPtr<IDXGISwapChain1> chain;
  if (FAILED(factory->CreateSwapChainForComposition(m_dev.Get(), &desc, nullptr, &chain)))
    return false;
  ComPtr<IDXGISurface> surface;
  if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&surface)))) return false;
  ComPtr<ID2D1Bitmap1> target;
  if (FAILED(m_dc->CreateBitmapFromDxgiSurface(
          surface.Get(),
          D2D1::BitmapProperties1(
              D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
          &target)))
    return false;
  ComPtr<IDXGISwapChain2> paced;
  if (FAILED(chain.As(&paced)) || FAILED(paced->SetMaximumFrameLatency(1))) return false;
  auto* const waitable = paced->GetFrameLatencyWaitableObject();
  if (attach && !m_comp.init(dxgi.Get(), m_hwnd, chain.Get())) {
    if (waitable != nullptr) CloseHandle(waitable);
    return false;
  }
  m_dc->SetTarget(nullptr);
  if (m_waitable != nullptr) CloseHandle(m_waitable);
  m_waitable = waitable;
  m_target = std::move(target);
  m_sc = std::move(chain);
  if (attach) {
    m_displayedChain = m_sc;
    m_comp.resize(m_w, m_h);
  }
  return true;
}

void Gfx::resize(UINT w, UINT h) {
  w = std::max<UINT>(1, w);
  h = std::max<UINT>(1, h);
  if (m_sc == nullptr || (w == m_w && h == m_h)) return;
  window_trace::Step const trace("prepare replacement buffers");
  UINT const oldW = m_w, oldH = m_h;
  m_w = w;
  m_h = h;
  // The existing composition visual and displayed chain stay untouched on failure.
  if (!createSwapChain(false)) {
    m_w = oldW;
    m_h = oldH;
    vw::Log("gfx: cannot prepare resized frame; retaining displayed frame");
  }
}

}  // namespace cr
