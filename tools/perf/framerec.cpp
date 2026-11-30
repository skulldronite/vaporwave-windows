#define NOMINMAX
// Records every new frame Windows composes for one monitor (Windows.Graphics.Capture): one line per frame with the time
// on the steady clock (the same clock the app logs).
// usage: framerec <seconds> <out.csv>      (records the primary monitor)
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <inspectable.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Graphics.DirectX.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>
#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "d3d11.lib")
using namespace winrt;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;
using namespace winrt::Windows::Graphics::DirectX::Direct3D11;

int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (argc < 3) {
        fprintf(stderr, "usage: framerec <seconds> <out.csv>\n");
        return 2;
    }
    double seconds = _wtof(argv[1]);
    init_apartment(apartment_type::multi_threaded);

    com_ptr<ID3D11Device> dev;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr,
                                 0, D3D11_SDK_VERSION, dev.put(), nullptr, nullptr))) {
        fprintf(stderr, "device failed\n");
        return 4;
    }
    com_ptr<IDXGIDevice> dxgi = dev.as<IDXGIDevice>();
    com_ptr<::IInspectable> insp;
    if (FAILED(CreateDirect3D11DeviceFromDXGIDevice(dxgi.get(), insp.put()))) {
        fprintf(stderr, "wrap failed\n");
        return 4;
    }
    IDirect3DDevice d3d = insp.as<IDirect3DDevice>();

    HMONITOR mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    auto interop = get_activation_factory<GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    GraphicsCaptureItem item{nullptr};
    HRESULT hr = interop->CreateForMonitor(mon, guid_of<GraphicsCaptureItem>(), put_abi(item));
    if (FAILED(hr)) {
        fprintf(stderr, "capture item failed %08x\n", (unsigned)hr);
        return 5;
    }

    auto pool =
        Direct3D11CaptureFramePool::CreateFreeThreaded(d3d, DirectXPixelFormat::B8G8R8A8UIntNormalized, 3, item.Size());
    std::mutex mu;
    std::vector<double> times;
    auto ms = [] {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
    };
    com_ptr<ID3D11DeviceContext> ctx;
    dev->GetImmediateContext(ctx.put());
    com_ptr<ID3D11Texture2D> mipTex, staging;
    com_ptr<ID3D11ShaderResourceView> mipSrv;
    std::vector<unsigned char> prev;
    const UINT kLevel = 4;  // a 1/16 scale copy of the screen: any visible change shows up in it
    std::vector<char> changed;
    pool.FrameArrived([&](Direct3D11CaptureFramePool const& p, auto&&) {
        auto frame = p.TryGetNextFrame();
        if (!frame) return;
        double t = ms();
        std::lock_guard<std::mutex> lock(mu);
        auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> src;
        access->GetInterface(guid_of<ID3D11Texture2D>(), src.put_void());
        D3D11_TEXTURE2D_DESC sd;
        src->GetDesc(&sd);
        if (!mipTex) {
            D3D11_TEXTURE2D_DESC d = sd;
            d.MipLevels = 0;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            d.CPUAccessFlags = 0;
            dev->CreateTexture2D(&d, nullptr, mipTex.put());
            dev->CreateShaderResourceView(mipTex.get(), nullptr, mipSrv.put());
            D3D11_TEXTURE2D_DESC st = sd;
            st.Width = std::max(1u, sd.Width >> kLevel);
            st.Height = std::max(1u, sd.Height >> kLevel);
            st.MipLevels = 1;
            st.Usage = D3D11_USAGE_STAGING;
            st.BindFlags = 0;
            st.MiscFlags = 0;
            st.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            dev->CreateTexture2D(&st, nullptr, staging.put());
        }
        ctx->CopySubresourceRegion(mipTex.get(), 0, 0, 0, 0, src.get(), 0, nullptr);
        ctx->GenerateMips(mipSrv.get());
        ctx->CopySubresourceRegion(staging.get(), 0, 0, 0, 0, mipTex.get(), kLevel, nullptr);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(staging.get(), 0, D3D11_MAP_READ, 0, &m))) {
            D3D11_TEXTURE2D_DESC st;
            staging->GetDesc(&st);
            std::vector<unsigned char> cur(st.Width * st.Height * 4);
            for (UINT y = 0; y < st.Height; ++y)
                memcpy(cur.data() + y * st.Width * 4, (unsigned char*)m.pData + y * m.RowPitch, st.Width * 4);
            ctx->Unmap(staging.get(), 0);
            long diff = 0;
            if (prev.size() == cur.size())
                for (size_t i = 0; i < cur.size(); ++i)
                    diff += std::abs((int)cur[i] - (int)prev[i]);
            changed.push_back(diff > 40 ? 1 : 0);
            prev.swap(cur);
        } else
            changed.push_back(0);
        times.push_back(t);
    });
    GraphicsCaptureSession session = pool.CreateCaptureSession(item);
    try {
        session.IsCursorCaptureEnabled(false);
    } catch (...) {}
    session.StartCapture();
    Sleep((DWORD)(seconds * 1000));
    session.Close();
    pool.Close();
    FILE* f = nullptr;
    _wfopen_s(&f, argv[2], L"w");
    fprintf(f, "t_ms,changed\n");
    {
        std::lock_guard<std::mutex> lock(mu);
        for (size_t i = 0; i < times.size() && i < changed.size(); ++i)
            fprintf(f, "%.3f,%d\n", times[i], (int)changed[i]);
    }
    fclose(f);
    return 0;
}
