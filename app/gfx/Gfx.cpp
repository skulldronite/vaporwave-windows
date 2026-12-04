#include "gfx/Gfx.h"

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
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_wic))))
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
    m_dc.Reset();
    HRESULT const hr = D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                         flags, nullptr, 0, D3D11_SDK_VERSION, &m_dev, nullptr, &m_ctx);
    if (FAILED(hr)) return false;
    m_software = warp;
    ComPtr<IDXGIDevice1> dxgi;
    m_dev.As(&dxgi);
    if (FAILED(m_d2d->CreateDevice(dxgi.Get(), &m_d2dDev))) return false;
    if (FAILED(m_d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_dc))) return false;
    m_dc->SetTextAntialiasMode(
        D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);  // ClearType is not available in a flip-model swap chain
    return true;
}

bool Gfx::createSwapChain() {
    ComPtr<IDXGIDevice1> dxgi;
    m_dev.As(&dxgi);
    ComPtr<IDXGIAdapter> adapter;
    dxgi->GetAdapter(&adapter);
    ComPtr<IDXGIFactory2> fac;
    adapter->GetParent(IID_PPV_ARGS(&fac));
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = m_w;
    sd.Height = m_h;
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.Scaling = DXGI_SCALING_NONE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    m_sc.Reset();
    if (FAILED(fac->CreateSwapChainForHwnd(m_dev.Get(), m_hwnd, &sd, nullptr, nullptr, &m_sc))) return false;
    fac->MakeWindowAssociation(m_hwnd, DXGI_MWA_NO_ALT_ENTER);
    ComPtr<IDXGISwapChain2> sc2;
    m_sc.As(&sc2);
    sc2->SetMaximumFrameLatency(1);
    if (m_waitable != nullptr) CloseHandle(m_waitable);
    m_waitable = sc2->GetFrameLatencyWaitableObject();
    createTarget();
    return m_target != nullptr;
}

void Gfx::createTarget() {
    m_target.Reset();
    ComPtr<IDXGISurface> surf;
    if (FAILED(m_sc->GetBuffer(0, IID_PPV_ARGS(&surf)))) return;
    m_dc->CreateBitmapFromDxgiSurface(
        surf.Get(),
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)),
        &m_target);
}

void Gfx::resize(UINT w, UINT h) {
    w = std::max<UINT>(1, w);
    h = std::max<UINT>(1, h);
    if ((m_sc == nullptr) || (w == m_w && h == m_h)) return;
    m_w = w;
    m_h = h;
    m_dc->SetTarget(nullptr);
    m_target.Reset();
    HRESULT const hr =
        m_sc->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT);
    if (FAILED(hr)) {
        recoverDevice();
        return;
    }
    ComPtr<IDXGISwapChain2> sc2;
    m_sc.As(&sc2);
    if (m_waitable != nullptr) CloseHandle(m_waitable);
    m_waitable = sc2->GetFrameLatencyWaitableObject();
    createTarget();
}

bool Gfx::begin(float dpi) {
    if ((m_dc == nullptr) || (m_target == nullptr) || m_inFrame) return false;
    m_dc->SetTarget(m_target.Get());
    m_dc->SetDpi(dpi, dpi);
    m_dc->BeginDraw();
    m_inFrame = true;
    return true;
}

void Gfx::end() {
    if (!m_inFrame) return;
    m_inFrame = false;
    HRESULT hr = m_dc->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        recoverDevice();
        return;
    }
    hr = m_sc->Present(1, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) recoverDevice();
}

bool Gfx::recoverDevice() {
    vw::Log("gfx: device lost, recreating");
    bool const warp = m_software;
    m_inFrame = false;
    if (m_dc != nullptr) m_dc->SetTarget(nullptr);
    m_target.Reset();
    m_sc.Reset();
    m_dc.Reset();
    m_d2dDev.Reset();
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
    m_sc.Reset();
    m_dc.Reset();
    m_d2dDev.Reset();
    m_ctx.Reset();
    m_dev.Reset();
}

}  // namespace cr
