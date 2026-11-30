// Records every new frame Windows composes for the primary monitor (Windows.Graphics.Capture) and writes one CSV line
// per frame: the time on the steady clock (the same clock the app logs) and whether the picture changed.
//
// usage: framerec <seconds> <out.csv>
//
// Only a 1/16-scale copy of each frame is compared with the previous one, so no picture is ever kept.
#include "util/Owner.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <inspectable.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Graphics.DirectX.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace {

namespace capture = winrt::Windows::Graphics::Capture;
namespace directx = winrt::Windows::Graphics::DirectX;
namespace d3d = winrt::Windows::Graphics::DirectX::Direct3D11;

constexpr UINT kMipLevel = 4;                   // 1/16 scale: any visible change still shows up
constexpr std::uint64_t kChangeThreshold = 40;  // summed channel difference below which a frame counts as unchanged
constexpr double kMaxSeconds = 3600.0;

struct FileCloser {
    void operator()(gsl::owner<std::FILE*> file) const noexcept { static_cast<void>(std::fclose(file)); }
};
using UniqueFile = std::unique_ptr<std::FILE, FileCloser>;

struct Sample {
    double timeMs = 0;
    bool changed = false;
};

double NowMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::optional<double> ParseSeconds(const wchar_t* text) {
    wchar_t* end = nullptr;
    const double value = std::wcstod(text, &end);
    if (end == text || *end != L'\0' || !(value > 0.0) || value > kMaxSeconds) return std::nullopt;
    return value;
}

// Compares each frame with the one before it, using a small mip level of the screen read back to the CPU.
class ChangeDetector {
public:
    explicit ChangeDetector(winrt::com_ptr<ID3D11Device> device) : m_device(std::move(device)) {
        m_device->GetImmediateContext(m_context.put());
    }

    // Returns whether `frame` differs from the previous one; throws winrt::hresult_error on a Direct3D failure.
    bool changed(const capture::Direct3D11CaptureFrame& frame) {
        const auto access =
            frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        winrt::com_ptr<ID3D11Texture2D> source;
        winrt::check_hresult(access->GetInterface(winrt::guid_of<ID3D11Texture2D>(), source.put_void()));
        D3D11_TEXTURE2D_DESC desc{};
        source->GetDesc(&desc);
        if (!m_mipTexture) createTextures(desc);

        m_context->CopySubresourceRegion(m_mipTexture.get(), 0, 0, 0, 0, source.get(), 0, nullptr);
        m_context->GenerateMips(m_mipView.get());
        m_context->CopySubresourceRegion(m_staging.get(), 0, 0, 0, 0, m_mipTexture.get(), kMipLevel, nullptr);

        D3D11_MAPPED_SUBRESOURCE mapped{};
        winrt::check_hresult(m_context->Map(m_staging.get(), 0, D3D11_MAP_READ, 0, &mapped));
        const std::size_t rowBytes = static_cast<std::size_t>(m_smallWidth) * 4;
        std::vector<unsigned char> current(rowBytes * m_smallHeight);
        const auto* rows = static_cast<const unsigned char*>(mapped.pData);
        for (UINT y = 0; y < m_smallHeight; ++y) {
            std::memcpy(current.data() + (y * rowBytes), rows + (static_cast<std::size_t>(y) * mapped.RowPitch),
                        rowBytes);
        }
        m_context->Unmap(m_staging.get(), 0);

        std::uint64_t difference = 0;
        if (m_previous.size() == current.size()) {
            for (std::size_t i = 0; i < current.size(); ++i) {
                difference += static_cast<std::uint64_t>(std::abs(int{current[i]} - int{m_previous[i]}));
            }
        }
        m_previous.swap(current);
        return difference > kChangeThreshold;
    }

private:
    void createTextures(const D3D11_TEXTURE2D_DESC& screen) {
        D3D11_TEXTURE2D_DESC mip = screen;
        mip.MipLevels = 0;
        mip.Usage = D3D11_USAGE_DEFAULT;
        mip.BindFlags = UINT{D3D11_BIND_SHADER_RESOURCE} | UINT{D3D11_BIND_RENDER_TARGET};
        mip.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        mip.CPUAccessFlags = 0;
        winrt::check_hresult(m_device->CreateTexture2D(&mip, nullptr, m_mipTexture.put()));
        winrt::check_hresult(m_device->CreateShaderResourceView(m_mipTexture.get(), nullptr, m_mipView.put()));

        m_smallWidth = std::max(1U, screen.Width >> kMipLevel);
        m_smallHeight = std::max(1U, screen.Height >> kMipLevel);
        D3D11_TEXTURE2D_DESC staging = screen;
        staging.Width = m_smallWidth;
        staging.Height = m_smallHeight;
        staging.MipLevels = 1;
        staging.Usage = D3D11_USAGE_STAGING;
        staging.BindFlags = 0;
        staging.MiscFlags = 0;
        staging.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        winrt::check_hresult(m_device->CreateTexture2D(&staging, nullptr, m_staging.put()));
    }

    winrt::com_ptr<ID3D11Device> m_device;
    winrt::com_ptr<ID3D11DeviceContext> m_context;
    winrt::com_ptr<ID3D11Texture2D> m_mipTexture;
    winrt::com_ptr<ID3D11ShaderResourceView> m_mipView;
    winrt::com_ptr<ID3D11Texture2D> m_staging;
    UINT m_smallWidth = 1;
    UINT m_smallHeight = 1;
    std::vector<unsigned char> m_previous;
};

int Record(double seconds, const wchar_t* outPath) {
    winrt::com_ptr<ID3D11Device> device;
    winrt::check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                           nullptr, 0, D3D11_SDK_VERSION, device.put(), nullptr, nullptr));
    const auto dxgi = device.as<IDXGIDevice>();
    winrt::com_ptr<::IInspectable> inspectable;
    winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgi.get(), inspectable.put()));
    const auto winrtDevice = inspectable.as<d3d::IDirect3DDevice>();

    HMONITOR monitor = MonitorFromPoint(POINT{.x = 0, .y = 0}, MONITOR_DEFAULTTOPRIMARY);
    const auto interop = winrt::get_activation_factory<capture::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    capture::GraphicsCaptureItem item{nullptr};
    winrt::check_hresult(
        interop->CreateForMonitor(monitor, winrt::guid_of<capture::GraphicsCaptureItem>(), winrt::put_abi(item)));

    const auto pool = capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
        winrtDevice, directx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 3, item.Size());

    std::mutex mutex;
    std::vector<Sample> samples;
    std::optional<winrt::hresult> failure;  // the first Direct3D error inside the frame handler, if any
    ChangeDetector detector(device);
    // The handler runs on a capture thread, where an exception would end the process: errors are kept for later.
    pool.FrameArrived([&](const capture::Direct3D11CaptureFramePool& sender, const auto& /*unused*/) {
        const auto frame = sender.TryGetNextFrame();
        if (!frame) return;
        const double time = NowMs();
        const std::scoped_lock lock(mutex);
        if (failure) return;
        try {
            samples.push_back(Sample{.timeMs = time, .changed = detector.changed(frame)});
        } catch (const winrt::hresult_error& error) {
            failure = error.code();
        }
    });

    const auto session = pool.CreateCaptureSession(item);
    // Hiding the cursor needs Windows 10 2004; on older versions the cursor is recorded too, which is harmless.
    if (winrt::Windows::Foundation::Metadata::ApiInformation::IsPropertyPresent(
            L"Windows.Graphics.Capture.GraphicsCaptureSession", L"IsCursorCaptureEnabled")) {
        session.IsCursorCaptureEnabled(false);
    }
    session.StartCapture();
    Sleep(static_cast<DWORD>(seconds * 1000.0));
    session.Close();
    pool.Close();
    {
        const std::scoped_lock lock(mutex);
        if (failure) winrt::throw_hresult(*failure);
    }

    std::FILE* raw = nullptr;
    if (_wfopen_s(&raw, outPath, L"w") != 0 || raw == nullptr) {
        static_cast<void>(std::fwprintf(stderr, L"framerec: cannot write '%ls'\n", outPath));
        return 3;
    }
    const UniqueFile out{raw};
    static_cast<void>(std::fputs("t_ms,changed\n", out.get()));
    const std::scoped_lock lock(mutex);
    for (const Sample& sample : samples) {
        static_cast<void>(std::fprintf(out.get(), "%.3f,%d\n", sample.timeMs, sample.changed ? 1 : 0));
    }
    return 0;
}

}  // namespace

extern "C" int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const std::vector<const wchar_t*> args(argv, argv + argc);
    const std::optional<double> seconds = args.size() == 3 ? ParseSeconds(args[1]) : std::nullopt;
    if (!seconds) {
        static_cast<void>(std::fputs("usage: framerec <seconds (0-3600)> <out.csv>\n", stderr));
        return 2;
    }
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        return Record(*seconds, args[2]);
    } catch (const winrt::hresult_error& error) {
        static_cast<void>(std::fwprintf(stderr, L"framerec: %ls (0x%08X)\n", error.message().c_str(),
                                        static_cast<unsigned>(error.code().value)));
        return 4;
    }
}
