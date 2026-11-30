// A throw-away test bench for the custom-renderer decision. It is NOT part of the app: it opens a borderless fullscreen
// window, draws UI-like content with Direct2D + DirectWrite into a flip-model DXGI swap chain paced by the display
// (like a game), and measures how the frame costs behave. Every scene is a stand-in for a real screen of Vaporwave.
//
// usage: crtest --scene grid|list|text|glowcached|glowlive|idle|still  [--seconds 6] [--out result.txt]
//               [--icons vw_icons.ttf] [--speed 3000] [--layouts cached|live]
#define NOMINMAX
#include <windows.h>
#include <d2d1_3.h>
#include <d2d1effects.h>
#include <d3d11_1.h>
#include <dwrite_3.h>
#include <dxgi1_3.h>
#include <psapi.h>
#include <wrl/client.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "dxguid.lib")
using Microsoft::WRL::ComPtr;

static double NowMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Args {
    std::wstring scene = L"grid", out = L"crtest_result.txt", icons;
    double seconds = 6, speed = 3000;
    bool liveLayouts = false,
         warp = false;  // warp: render on the CPU (what a machine without a usable GPU falls back to)
};
static Args ParseArgs() {
    Args a;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i + 1 < argc; i += 2) {
        std::wstring k = argv[i], v = argv[i + 1];
        if (k == L"--scene")
            a.scene = v;
        else if (k == L"--seconds")
            a.seconds = _wtof(v.c_str());
        else if (k == L"--out")
            a.out = v;
        else if (k == L"--icons")
            a.icons = v;
        else if (k == L"--speed")
            a.speed = _wtof(v.c_str());
        else if (k == L"--layouts")
            a.liveLayouts = v == L"live";
        else if (k == L"--warp")
            a.warp = v == L"1";
    }
    LocalFree(argv);
    return a;
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) {
        DestroyWindow(h);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

struct Stats {
    std::vector<double> v;
    void add(double x) { v.push_back(x); }
    double avg() const {
        if (v.empty()) return 0;
        double s = 0;
        for (double x : v)
            s += x;
        return s / v.size();
    }
    double pct(double p) const {
        if (v.empty()) return 0;
        auto c = v;
        std::sort(c.begin(), c.end());
        return c[std::min(c.size() - 1, (size_t)(c.size() * p))];
    }
    double mx() const { return v.empty() ? 0 : *std::max_element(v.begin(), v.end()); }
};

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    timeBeginPeriod(1);
    Args args = ParseArgs();

    // ---- window: borderless, covering the primary monitor ----
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = L"crtest";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    RegisterClassW(&wc);
    int W = GetSystemMetrics(SM_CXSCREEN), H = GetSystemMetrics(SM_CYSCREEN);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, L"crtest", L"crtest", WS_POPUP | WS_VISIBLE, 0, 0, W, H, nullptr,
                                nullptr, inst, nullptr);
    SetForegroundWindow(hwnd);

    // ---- D3D11 / D2D / DirectWrite ----
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    D3D11CreateDevice(nullptr, args.warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr,
                      D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    ComPtr<IDXGIDevice1> dxgiDev;
    dev.As(&dxgiDev);
    ComPtr<ID2D1Factory1> d2d;
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf());
    ComPtr<ID2D1Device> d2dDev;
    d2d->CreateDevice(dxgiDev.Get(), &d2dDev);
    ComPtr<ID2D1DeviceContext> dc;
    d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc);
    ComPtr<IDXGIAdapter> adapter;
    dxgiDev->GetAdapter(&adapter);
    ComPtr<IDXGIFactory2> fac;
    adapter->GetParent(IID_PPV_ARGS(&fac));
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = W;
    sd.Height = H;
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.Scaling = DXGI_SCALING_NONE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    ComPtr<IDXGISwapChain1> sc;
    fac->CreateSwapChainForHwnd(dev.Get(), hwnd, &sd, nullptr, nullptr, &sc);
    ComPtr<IDXGISwapChain2> sc2;
    sc.As(&sc2);
    sc2->SetMaximumFrameLatency(1);
    HANDLE waitable = sc2->GetFrameLatencyWaitableObject();
    ComPtr<IDXGISurface> surf;
    sc->GetBuffer(0, IID_PPV_ARGS(&surf));
    ComPtr<ID2D1Bitmap1> target;
    dc->CreateBitmapFromDxgiSurface(
        surf.Get(),
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
        &target);
    dc->SetTarget(target.Get());
    dc->SetTextAntialiasMode(
        D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);  // text in a flip-model swap chain is drawn without ClearType

    ComPtr<IDWriteFactory5> dw;
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), (IUnknown**)dw.GetAddressOf());
    ComPtr<IDWriteTextFormat> fTitle, fSub, fRow, fBig;
    dw->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                         DWRITE_FONT_STRETCH_NORMAL, 14, L"en-us", &fTitle);
    dw->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                         DWRITE_FONT_STRETCH_NORMAL, 12.5f, L"en-us", &fSub);
    dw->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                         DWRITE_FONT_STRETCH_NORMAL, 14, L"en-us", &fRow);
    dw->CreateTextFormat(L"Segoe UI Variable Display", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
                         DWRITE_FONT_STRETCH_NORMAL, 34, L"en-us", &fBig);
    for (auto* f : {fTitle.Get(), fSub.Get(), fRow.Get()}) {
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    ComPtr<IDWriteInlineObject> ell;
    dw->CreateEllipsisTrimmingSign(fTitle.Get(), &ell);
    DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    for (auto* f : {fTitle.Get(), fSub.Get(), fRow.Get()})
        f->SetTrimming(&trim, ell.Get());

    // the icon font, loaded straight from its file (no resource-index indirection that can fail on another machine)
    ComPtr<IDWriteTextFormat> fIcon;
    bool iconsOk = false;
    if (!args.icons.empty()) {
        ComPtr<IDWriteFontSetBuilder1> b;
        ComPtr<IDWriteFontFile> ff;
        if (SUCCEEDED(dw->CreateFontSetBuilder(&b)) &&
            SUCCEEDED(dw->CreateFontFileReference(args.icons.c_str(), nullptr, &ff)) &&
            SUCCEEDED(b->AddFontFile(ff.Get()))) {
            ComPtr<IDWriteFontSet> fs;
            ComPtr<IDWriteFontCollection1> col;
            if (SUCCEEDED(b->CreateFontSet(&fs)) && SUCCEEDED(dw->CreateFontCollectionFromFontSet(fs.Get(), &col)))
                iconsOk = SUCCEEDED(dw->CreateTextFormat(L"Vaporwave Icons", col.Get(), DWRITE_FONT_WEIGHT_NORMAL,
                                                         DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 22,
                                                         L"en-us", &fIcon));
        }
    }

    // ---- content: 256 distinct "covers" (bitmaps), 1663 library items ----
    const int kCovers = 256, kItems = 1663;
    std::vector<ComPtr<ID2D1Bitmap1>> covers(kCovers);
    std::vector<ComPtr<ID2D1BitmapBrush1>> brushes(kCovers);
    {
        std::vector<uint32_t> px(256 * 256);
        for (int i = 0; i < kCovers; ++i) {
            for (int y = 0; y < 256; ++y)
                for (int x = 0; x < 256; ++x) {
                    float h = (i * 37 % 360) / 360.0f,
                          d = std::sqrt((float)((x - 128) * (x - 128) + (y - 128) * (y - 128))) / 180.0f;
                    float r = 0.5f + 0.5f * std::sin(6.28f * (h + d)),
                          g = 0.5f + 0.5f * std::sin(6.28f * (h + d + 0.33f)),
                          bl = 0.5f + 0.5f * std::sin(6.28f * (h + d + 0.66f));
                    px[y * 256 + x] =
                        0xFF000000 | ((uint32_t)(r * 255) << 16) | ((uint32_t)(g * 255) << 8) | (uint32_t)(bl * 255);
                }
            dc->CreateBitmap(
                D2D1::SizeU(256, 256), px.data(), 256 * 4,
                D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,
                                        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
                &covers[i]);
            D2D1_BITMAP_BRUSH_PROPERTIES1 bp = D2D1::BitmapBrushProperties1(
                D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR);
            dc->CreateBitmapBrush(covers[i].Get(), &bp, nullptr, &brushes[i]);
        }
    }
    ComPtr<ID2D1SolidColorBrush> white, dim, panel, hover, accent;
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);
    dc->CreateSolidColorBrush(D2D1::ColorF(0.62f, 0.64f, 0.70f, 1), &dim);
    dc->CreateSolidColorBrush(D2D1::ColorF(0.09f, 0.10f, 0.12f, 1), &panel);
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.07f), &hover);
    dc->CreateSolidColorBrush(D2D1::ColorF(0.35f, 0.5f, 0.95f, 1), &accent);

    auto Layout = [&](const wchar_t* s, IDWriteTextFormat* f, float w, float h) {
        ComPtr<IDWriteTextLayout> l;
        dw->CreateTextLayout(s, (UINT32)wcslen(s), f, w, h, &l);
        return l;
    };
    // cached text layouts (what a real UI would build once per item, as it does with its text blocks today)
    double tLay0 = NowMs();
    struct Item {
        ComPtr<IDWriteTextLayout> t1, t2, t3, t4;
        wchar_t a[64], b[64], c[64], d[16];
    };
    std::vector<Item> items(kItems);
    for (int i = 0; i < kItems; ++i) {
        Item& it = items[i];
        swprintf_s(it.a, L"Song title number %d (feat. Somebody)", i);
        swprintf_s(it.b, L"Artist %d, Another Artist", i % 97);
        swprintf_s(it.c, L"Album name %d (Deluxe Edition)", i % 211);
        swprintf_s(it.d, L"%d:%02d", 2 + i % 4, i % 60);
        it.t1 = Layout(it.a, fTitle.Get(), 170, 20);
        it.t2 = Layout(it.b, fSub.Get(), 170, 18);
        it.t3 = Layout(it.c, fRow.Get(), 360, 20);
        it.t4 = Layout(it.d, fSub.Get(), 60, 18);
    }
    double layoutBuildMs = NowMs() - tLay0;

    // a pre-blurred glow (what a "soft pulse" would use), and a source for the live-blur test
    ComPtr<ID2D1Bitmap1> glow;
    {
        ComPtr<ID2D1Bitmap1> src;
        dc->CreateBitmap(
            D2D1::SizeU(900, 900), nullptr, 0,
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &src);
        dc->CreateBitmap(
            D2D1::SizeU(900, 900), nullptr, 0,
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &glow);
        ComPtr<ID2D1SolidColorBrush> g;
        dc->CreateSolidColorBrush(D2D1::ColorF(0.3f, 0.55f, 1.0f, 1), &g);
        dc->SetTarget(src.Get());
        dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(170, 170, 730, 730), 26, 26), g.Get());
        dc->EndDraw();
        ComPtr<ID2D1Effect> blur;
        dc->CreateEffect(CLSID_D2D1GaussianBlur, &blur);
        blur->SetInput(0, src.Get());
        blur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 60.0f);
        dc->SetTarget(glow.Get());
        dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        dc->DrawImage(blur.Get());
        dc->EndDraw();
        dc->SetTarget(target.Get());
        // keep the source for the live-blur scene
        glow.As(&src);  // (the glow bitmap itself is reused as the live source below - same size and content class)
    }
    ComPtr<ID2D1Effect> liveBlur;
    dc->CreateEffect(CLSID_D2D1GaussianBlur, &liveBlur);
    liveBlur->SetInput(0, glow.Get());
    liveBlur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 60.0f);

    // GPU timing queries (a small ring)
    struct Q {
        ComPtr<ID3D11Query> disj, t0, t1;
        bool pending = false;
    };
    Q qs[4];
    for (auto& q : qs) {
        D3D11_QUERY_DESC d{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
        dev->CreateQuery(&d, &q.disj);
        D3D11_QUERY_DESC t{D3D11_QUERY_TIMESTAMP, 0};
        dev->CreateQuery(&t, &q.t0);
        dev->CreateQuery(&t, &q.t1);
    }

    // ---- scenes ----
    auto DrawCardText = [&](const Item& it, float x, float y) {
        dc->DrawTextLayout(D2D1::Point2F(x, y), it.t1.Get(), white.Get());
        dc->DrawTextLayout(D2D1::Point2F(x, y + 20), it.t2.Get(), dim.Get());
    };
    auto RoundedImage = [&](int cover, float x, float y, float size, float radius) {
        auto& b = brushes[cover % kCovers];
        b->SetTransform(D2D1::Matrix3x2F::Scale(size / 256.0f, size / 256.0f) * D2D1::Matrix3x2F::Translation(x, y));
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + size, y + size), radius, radius), b.Get());
    };
    double tStart = NowMs();
    auto SceneGrid = [&](double t) {
        const float cw = 190, ch = 255, gap = 22;
        int cols = std::max(1, (int)((W - 280) / (cw + gap)));
        int totalRows = (kItems + cols - 1) / cols;
        double total = totalRows * (ch + gap);
        float off = (float)std::fmod(t * args.speed / 1000.0, total - H);
        int r0 = std::max(0, (int)(off / (ch + gap)));
        for (int r = r0; r < totalRows && r * (ch + gap) - off < H; ++r)
            for (int c = 0; c < cols; ++c) {
                int i = r * cols + c;
                if (i >= kItems) break;
                float x = 260 + c * (cw + gap), y = r * (ch + gap) - off + 20;
                if (i % 7 == 0)
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x - 10, y - 10, x + cw, y + ch), 18, 18),
                                             hover.Get());
                RoundedImage(i, x, y, 170, 14);
                if (args.liveLayouts) {
                    auto l1 = Layout(items[i].a, fTitle.Get(), 170, 20);
                    auto l2 = Layout(items[i].b, fSub.Get(), 170, 18);
                    dc->DrawTextLayout(D2D1::Point2F(x, y + 180), l1.Get(), white.Get());
                    dc->DrawTextLayout(D2D1::Point2F(x, y + 200), l2.Get(), dim.Get());
                } else
                    DrawCardText(items[i], x, y + 180);
            }
        // a sidebar and a title bar so the frame resembles the app
        dc->FillRectangle(D2D1::RectF(0, 0, 240, (float)H), panel.Get());
        dc->DrawText(L"Albums", 6, fBig.Get(), D2D1::RectF(268, 0, 600, 40), white.Get());
    };
    auto SceneList = [&](double t) {
        const float rh = 58;
        double total = kItems * rh;
        float off = (float)std::fmod(t * args.speed / 1000.0, total - H);
        int r0 = std::max(0, (int)(off / rh));
        for (int r = r0; r < kItems && r * rh - off < H; ++r) {
            float y = r * rh - off;
            const Item& it = items[r];
            if (r % 5 == 0)
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(260, y, W - 30.0f, y + 56), 12, 12),
                                         hover.Get());
            RoundedImage(r, 272, y + 8, 40, 8);
            dc->DrawTextLayout(D2D1::Point2F(328, y + 8), it.t1.Get(), white.Get());
            dc->DrawTextLayout(D2D1::Point2F(328, y + 30), it.t2.Get(), dim.Get());
            dc->DrawTextLayout(D2D1::Point2F(W * 0.55f, y + 18), it.t3.Get(), dim.Get());
            dc->DrawTextLayout(D2D1::Point2F(W - 150.0f, y + 18), it.t4.Get(), dim.Get());
            if (iconsOk)
                dc->DrawText(r % 3 ? L"\xE00C" : L"\xE00B", 1, fIcon.Get(),
                             D2D1::RectF(W - 80.0f, y + 14, W - 40.0f, y + 44), r % 3 ? dim.Get() : accent.Get());
        }
        dc->FillRectangle(D2D1::RectF(0, 0, 240, (float)H), panel.Get());
    };
    auto SceneText = [&](double t) {  // worst case: 400 text layouts built and drawn from scratch every frame
        for (int i = 0; i < 400; ++i) {
            wchar_t s[64];
            swprintf_s(s, L"Live layout %d at t=%.2f", i, t);
            auto l = Layout(s, fRow.Get(), 400, 20);
            dc->DrawTextLayout(D2D1::Point2F(40.0f + (i % 5) * 480, 30.0f + (i / 5) * 24), l.Get(), white.Get());
        }
    };
    auto SceneGlow = [&](double t, bool live) {
        float pulse = 0.55f + 0.45f * (float)std::sin(t * 4.5);
        float cx = W / 2.0f - 450, cy = H / 2.0f - 450;
        if (live) {
            dc->SetTransform(D2D1::Matrix3x2F::Translation(cx, cy));
            dc->DrawImage(liveBlur.Get(), D2D1::Point2F(0, 0));
            dc->SetTransform(D2D1::Matrix3x2F::Identity());
        } else
            dc->DrawBitmap(glow.Get(), D2D1::RectF(cx, cy, cx + 900, cy + 900), pulse, D2D1_INTERPOLATION_MODE_LINEAR);
        RoundedImage(7, W / 2.0f - 280, H / 2.0f - 280, 560, 26);
        dc->DrawText(L"FULL_VIDEO_WITHOUT_EDITING_2.2_1.mp4", 36, fBig.Get(),
                     D2D1::RectF(W / 2.0f - 450, H / 2.0f + 300, W / 2.0f + 450, H / 2.0f + 350), white.Get());
    };

    std::wstring sc_ = args.scene;
    bool still = sc_ == L"still", idle = sc_ == L"idle";
    auto Draw = [&](double t) {
        dc->Clear(D2D1::ColorF(0.047f, 0.05f, 0.058f, 1));
        if (sc_ == L"grid" || still)
            SceneGrid(still ? 0.0 : t);
        else if (sc_ == L"list")
            SceneList(t);
        else if (sc_ == L"text")
            SceneText(t);
        else if (sc_ == L"glowcached")
            SceneGlow(t, false);
        else if (sc_ == L"glowlive")
            SceneGlow(t, true);
        else if (idle)
            SceneGrid(0.0);
    };

    // ---- run ----
    double warm = 2000;  // ignore the first 2 s (start-up / first-frame costs)
    double tBeginRun = NowMs(), tMeasure0 = 0, tMeasure1 = 0;
    Stats cpu, present, gpu, interval;
    long frames = 0;
    PROCESS_MEMORY_COUNTERS pmc{};
    FILETIME c0, e0, k0, u0, c1, e1, k1, u1;
    GetProcessTimes(GetCurrentProcess(), &c0, &e0, &k0, &u0);
    double lastPresent = 0;
    int qi = 0;
    MSG msg{};
    bool running = true;
    long measuredFrames = 0;
    if (idle) {
        // draw once, then do nothing: this is the cost of a window that is simply open
        dc->BeginDraw();
        Draw(0);
        dc->EndDraw();
        sc->Present(1, 0);
        FILETIME a0, a1, b0, b1;
        GetProcessTimes(GetCurrentProcess(), &c0, &e0, &k0, &u0);
        double t0 = NowMs();
        while (NowMs() - t0 < args.seconds * 1000) {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        GetProcessTimes(GetCurrentProcess(), &c1, &e1, &k1, &u1);
        auto ft = [](FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000.0; };
        double cpuMs = (ft(k1) - ft(k0)) + (ft(u1) - ft(u0));
        GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
        FILE* f = nullptr;
        _wfopen_s(&f, args.out.c_str(), L"a");
        fprintf(f,
                "CRTEST scene idle | layoutsBuilt %.0f ms | idle cpu %.2f %% of one core over %.1f s | working set "
                "%.0f MB | icons %d\n",
                layoutBuildMs, 100.0 * cpuMs / (NowMs() - t0), (NowMs() - t0) / 1000, pmc.WorkingSetSize / 1048576.0,
                (int)iconsOk);
        fclose(f);
        return 0;
    }
    if (still) {
        dc->BeginDraw();
        Draw(0);
        dc->EndDraw();
        sc->Present(1, 0);
        double t0 = NowMs();
        while (NowMs() - t0 < args.seconds * 1000) {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        return 0;
    }
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) running = false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;
        WaitForSingleObjectEx(waitable, 100, TRUE);
        double t = NowMs() - tBeginRun;
        bool measuring = t > warm;
        if (measuring && tMeasure0 == 0) {
            tMeasure0 = NowMs();
            GetProcessTimes(GetCurrentProcess(), &c0, &e0, &k0, &u0);
        }
        if (t > warm + args.seconds * 1000) break;
        Q& q = qs[qi];
        ctx->Begin(q.disj.Get());
        ctx->End(q.t0.Get());
        double a = NowMs();
        dc->BeginDraw();
        Draw(t / 1000.0);
        dc->EndDraw();
        double b = NowMs();
        ctx->End(q.t1.Get());
        ctx->End(q.disj.Get());
        q.pending = true;
        sc->Present(1, 0);
        double c = NowMs();
        if (measuring) {
            cpu.add(b - a);
            present.add(c - b);
            if (lastPresent > 0) interval.add(c - lastPresent);
            ++measuredFrames;
        }
        lastPresent = c;
        // collect the oldest finished GPU query
        Q& old = qs[(qi + 1) % 4];
        if (old.pending) {
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
            UINT64 s0 = 0, s1 = 0;
            if (ctx->GetData(old.disj.Get(), &dj, sizeof(dj), 0) == S_OK &&
                ctx->GetData(old.t0.Get(), &s0, 8, 0) == S_OK && ctx->GetData(old.t1.Get(), &s1, 8, 0) == S_OK) {
                if (!dj.Disjoint && measuring) gpu.add((s1 - s0) * 1000.0 / dj.Frequency);
                old.pending = false;
            }
        }
        qi = (qi + 1) % 4;
        ++frames;
    }
    tMeasure1 = NowMs();
    GetProcessTimes(GetCurrentProcess(), &c1, &e1, &k1, &u1);
    auto ft = [](FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000.0; };
    double cpuMs = (ft(k1) - ft(k0)) + (ft(u1) - ft(u0)), sec = (tMeasure1 - tMeasure0) / 1000.0;
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    FILE* f = nullptr;
    _wfopen_s(&f, args.out.c_str(), L"a");
    fprintf(
        f,
        "CRTEST scene %ls%s | layouts %s | %.3f | %.3f | frames %ld (%.1f/s) | present interval avg %.2f p95 %.2f max "
        "%.1f ms | cpu build avg %.2f p95 %.2f max %.2f ms | present call avg %.2f p95 %.2f ms | gpu avg %.2f p95 %.2f "
        "max %.2f ms | process cpu %.0f %% of one core | working set %.0f MB | layoutsBuilt %.0f ms | icons %d\n",
        args.scene.c_str(), args.warp ? " (WARP, software)" : "", args.liveLayouts ? "live" : "cached", tMeasure0,
        tMeasure1, measuredFrames, measuredFrames / sec, interval.avg(), interval.pct(0.95), interval.mx(), cpu.avg(),
        cpu.pct(0.95), cpu.mx(), present.avg(), present.pct(0.95), gpu.avg(), gpu.pct(0.95), gpu.mx(),
        100.0 * cpuMs / (sec * 1000.0), pmc.WorkingSetSize / 1048576.0, layoutBuildMs, (int)iconsOk);
    fclose(f);
    DestroyWindow(hwnd);
    return 0;
}
