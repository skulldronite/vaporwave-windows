#pragma once
// The graphics device: Direct3D 11 + a flip-model swap chain that waits on the display (so frames are paced by the
// monitor's refresh rate, like a game) + Direct2D for drawing + DirectWrite for text + WIC for image decoding.
// Everything is used from the UI thread only.
#include <windows.h>
#include <d2d1_3.h>
#include <d3d11_1.h>
#include <dwrite_3.h>
#include <dxgi1_3.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>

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
    void resize(UINT pxW, UINT pxH);  // after the window's client size changed
    bool begin(float dpi);            // starts a frame (false: nothing to draw into)
    void end();                       // finishes the frame and presents it
    bool recoverDevice();             // shared production recovery path; callable by owned device-loss tests

    [[nodiscard]] HANDLE frameWaitable() const {
        return m_waitable;
    }  // signalled when the display is ready for the next frame
    [[nodiscard]] ID2D1DeviceContext* dc() const { return m_dc.Get(); }
    [[nodiscard]] ID2D1Factory1* d2d() const { return m_d2d.Get(); }
    [[nodiscard]] IDWriteFactory5* dw() const { return m_dw.Get(); }
    [[nodiscard]] IWICImagingFactory* wic() const { return m_wic.Get(); }
    // goes up whenever the device had to be recreated; anything cached from the device (bitmaps, brushes) must be
    // rebuilt
    [[nodiscard]] uint32_t generation() const { return m_generation; }
    [[nodiscard]] bool software() const { return m_software; }  // running on the CPU renderer (no usable GPU)
    [[nodiscard]] UINT width() const { return m_w; }
    [[nodiscard]] UINT height() const { return m_h; }

private:
    bool createDevice(bool warp);
    bool createSwapChain();
    void createTarget();
    void release();

    HWND m_hwnd = nullptr;
    ComPtr<ID3D11Device> m_dev;
    ComPtr<ID3D11DeviceContext> m_ctx;
    ComPtr<ID2D1Factory1> m_d2d;
    ComPtr<ID2D1Device> m_d2dDev;
    ComPtr<ID2D1DeviceContext> m_dc;
    ComPtr<IDXGISwapChain1> m_sc;
    ComPtr<ID2D1Bitmap1> m_target;
    ComPtr<IDWriteFactory5> m_dw;
    ComPtr<IWICImagingFactory> m_wic;
    HANDLE m_waitable = nullptr;
    UINT m_w = 0, m_h = 0;
    uint32_t m_generation = 1;
    bool m_software = false;
    bool m_inFrame = false;
};

}  // namespace cr
