// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/Gfx.h"

#include "gfx/LagLog.h"
#include "gfx/WindowTrace.h"
#include "util/Log.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace cr {

Gfx::~Gfx() {
  release();
}

bool Gfx::init(HWND hwnd, bool forceSoftware) {
  m_hwnd = hwnd;
  RECT rc{};
  GetClientRect(hwnd, &rc);
  m_w = static_cast<UINT>(std::max<LONG>(1, rc.right - rc.left));
  m_h = static_cast<UINT>(std::max<LONG>(1, rc.bottom - rc.top));

  D2D1_FACTORY_OPTIONS const opt{};
  if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &opt,
                               reinterpret_cast<void**>(m_d2d.GetAddressOf()))))
    return false;
  if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5),
                                 reinterpret_cast<IUnknown**>(m_dw.GetAddressOf()))))
    return false;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&m_wic))))
    return false;

  if (forceSoftware || !createDevice(false)) {
    vw::Log("gfx: no hardware device, falling back to the software renderer");
    if (!createDevice(true)) return false;
  }
  return createSwapChain();
}

bool Gfx::createDevice(bool warp) {
  UINT const flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
  m_dev.Reset();
  m_ctx.Reset();
  m_d2dDev.Reset();
  m_aux.Reset();
  m_dc.Reset();
  HRESULT const hr =
      D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr,
                        flags, nullptr, 0, D3D11_SDK_VERSION, &m_dev, nullptr, &m_ctx);
  if (FAILED(hr)) return false;
  m_software = warp;
  ComPtr<IDXGIDevice1> dxgi;
  m_dev.As(&dxgi);
  if (FAILED(m_d2d->CreateDevice(dxgi.Get(), &m_d2dDev))) return false;
  if (FAILED(m_d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_dc))) return false;
  m_dc->SetTextAntialiasMode(
      D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);  // ClearType is not available in a flip-model swap chain
  // Natural mode can still quantize vertical glyph coverage even with NO_SNAP. Symmetric
  // antialiasing gives fractional baselines coverage on both axes during scroll/transitions.
  ComPtr<IDWriteRenderingParams> defaults, smooth;
  if (SUCCEEDED(m_dw->CreateRenderingParams(&defaults)) &&
      SUCCEEDED(static_cast<IDWriteFactory*>(m_dw.Get())
                    ->CreateCustomRenderingParams(
                        defaults->GetGamma(), defaults->GetEnhancedContrast(),
                        defaults->GetClearTypeLevel(), defaults->GetPixelGeometry(),
                        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, &smooth)))
    m_dc->SetTextRenderingParams(smooth.Get());
  return true;
}

ID2D1DeviceContext* Gfx::aux() {
  if ((m_aux == nullptr) && (m_d2dDev != nullptr) &&
      SUCCEEDED(m_d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_aux))) {
    m_aux->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    ComPtr<IDWriteRenderingParams> params;
    m_dc->GetTextRenderingParams(&params);
    m_aux->SetTextRenderingParams(params.Get());
  }
  return m_aux.Get();
}

bool Gfx::begin(float dpi) {
  if ((m_dc == nullptr) || (m_target == nullptr) || m_inFrame) return false;
  m_dc->SetTarget(m_target.Get());
  m_dc->SetDpi(dpi, dpi);
  m_dc->BeginDraw();
  m_inFrame = true;
  return true;
}

bool Gfx::end() {
  if (!m_inFrame) return false;
  m_inFrame = false;
  HRESULT hr = m_dc->EndDraw();
  if (FAILED(hr)) {
    if (hr == D2DERR_RECREATE_TARGET) recoverDevice();
    return false;
  }
  trackGpu();
  {
    lag::Span const present("Present", 20);
    window_trace::Step const trace("Present");
    hr = m_sc->Present(1, 0);
  }
  if (FAILED(hr)) {
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) recoverDevice();
    return false;
  }
  // Only attach a replacement after it contains a successfully presented complete frame.
  m_comp.resize(m_w, m_h);
  if (!m_comp.apply(m_dc.Get(), m_displayedChain.Get() != m_sc.Get() ? m_sc.Get() : nullptr))
    return false;
  m_displayedChain = m_sc;
  return true;
}

void Gfx::pollGpu() {
  if (m_ctx == nullptr) return;
  while (!m_gpuFrames.empty() && m_ctx->GetData(m_gpuFrames.front().done.Get(), nullptr, 0,
                                                D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK)
    m_gpuFrames.pop_front();  // finished
}

bool Gfx::gpuBusy() {
  pollGpu();
  return m_gpuFrames.size() >= kMaxFramesInFlight;
}

void Gfx::waitForGpu(int maxMs) {
  auto const give_up = std::chrono::steady_clock::now() + std::chrono::milliseconds(maxMs);
  while (gpuBusy() && std::chrono::steady_clock::now() < give_up)
    Sleep(1);
}

void Gfx::trackGpu() {
  if (m_dev == nullptr || m_ctx == nullptr) return;
  auto const now = std::chrono::steady_clock::now();
  pollGpu();
  if (lag::Enabled() && !m_gpuFrames.empty()) {
    auto const age =
        std::chrono::duration_cast<std::chrono::milliseconds>(now - m_gpuFrames.front().issued)
            .count();
    if (age > 120 && now - m_gpuLogged > std::chrono::milliseconds(500)) {
      m_gpuLogged = now;
      lag::Note("GPU is behind: the oldest unfinished frame was sent {} ms ago, {} frames waiting",
                age, m_gpuFrames.size());
    }
  }
  D3D11_QUERY_DESC const desc{.Query = D3D11_QUERY_EVENT, .MiscFlags = 0};
  GpuFrame frame;
  if (m_gpuFrames.size() < 8 && SUCCEEDED(m_dev->CreateQuery(&desc, &frame.done))) {
    m_ctx->End(frame.done.Get());
    frame.issued = now;
    m_gpuFrames.push_back(std::move(frame));
  }
}

bool Gfx::recoverDevice() {
  vw::Log("gfx: device lost, recreating");
  bool const warp = m_software;
  m_inFrame = false;
  if (m_dc != nullptr) m_dc->SetTarget(nullptr);
  m_target.Reset();
  m_comp.release();
  m_sc.Reset();
  m_displayedChain.Reset();
  m_aux.Reset();
  m_dc.Reset();
  m_d2dDev.Reset();
  m_gpuFrames.clear();
  m_ctx.Reset();
  m_dev.Reset();
  if (!createDevice(warp) && !createDevice(true)) return false;
  if (!createSwapChain()) return false;
  ++m_generation;
  return true;
}

void Gfx::release() {
  if (m_dc != nullptr) m_dc->SetTarget(nullptr);
  if (m_waitable != nullptr) {
    CloseHandle(m_waitable);
    m_waitable = nullptr;
  }
  m_target.Reset();
  m_comp.release();
  m_sc.Reset();
  m_displayedChain.Reset();
  m_aux.Reset();
  m_dc.Reset();
  m_d2dDev.Reset();
  m_gpuFrames.clear();
  m_ctx.Reset();
  m_dev.Reset();
}

}  // namespace cr
