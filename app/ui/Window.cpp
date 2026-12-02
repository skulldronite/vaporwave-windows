#include "core/Anim.h"
#include "core/App.h"
#include "core/DropTarget.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/WindowInternal.h"
#include "util/File.h"
#include "util/Log.h"
#include "util/Text.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <limits>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

// ------------------------------------------------------------------------------------------------ setup
Window::~Window() {
    // Widgets call back into their host while they are destroyed (every widget calls forget(), a TextInput
    // unregisters its edit box). Members are destroyed in reverse order of declaration, which would tear down
    // m_edits and the focus state before m_root, so the widget tree is released here first, while everything it
    // reaches is still intact. Afterwards this window is no longer anyone's host.
    m_tip.reset();
    m_popups.clear();
    m_closing.clear();
    m_dead.clear();
    m_deferred.clear();
    m_pages.clear();
    m_tabs.clear();
    m_bench.reset();
    m_root.reset();
    if (H() == this) SetHost(nullptr);
}

bool Window::create(HINSTANCE inst, const WindowOptions& opt) {
    m_opt = opt;
    SetHost(this);
    WNDCLASSEXW wc{.cbSize = sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = Proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClass;
    wc.hIcon = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED));
    RegisterClassExW(&wc);

    // size in DIPs -> pixels on the monitor the window will open on
    POINT const pt{.x = 0, .y = 0};
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    UINT dx = 96, dy = 96;
    GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy);
    MONITORINFO mi{.cbSize = sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    if (dx > static_cast<UINT>(std::numeric_limits<int>::max())) return false;
    const auto dpi = static_cast<int>(dx);
    int w = MulDiv(opt.width, dpi, 96), h = MulDiv(opt.height, dpi, 96);
    w = std::min<int>(w, mi.rcWork.right - mi.rcWork.left - 40);
    h = std::min<int>(h, mi.rcWork.bottom - mi.rcWork.top - 40);
    const int x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2,
              y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2;
    // The window procedure links the new handle to this object during WM_NCCREATE (see Window::Proc).
    CreatingWindow() = this;
    HWND__* const created =
        CreateWindowExW(0, kClass, opt.title.c_str(), WS_OVERLAPPEDWINDOW, x, y, w, h, nullptr, nullptr, inst, nullptr);
    CreatingWindow() = nullptr;
    if (created == nullptr) return false;
    m_hwnd = created;
    m_dpi = static_cast<float>(GetDpiForWindow(m_hwnd));

    MARGINS const m{.cxLeftWidth = 0,
                    .cxRightWidth = 0,
                    .cyTopHeight = 1,
                    .cyBottomHeight = 0};  // keeps the window shadow although the frame is ours
    DwmExtendFrameIntoClientArea(m_hwnd, &m);
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);

    if (!m_gfx.init(m_hwnd, opt.warp)) {
        vw::Log("window: graphics init failed");
        return false;
    }
    m_gfxGen = m_gfx.generation();
    m_text.init(&m_gfx);
    m_images.init(&m_gfx, m_hwnd, WM_APP + 1);
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe;
    dir.resize(dir.find_last_of(L'\\') + 1);
    if (!m_text.loadFontFile((dir + L"assets\\vw_icons.ttf").c_str(), L"Vaporwave Icons"))
        vw::Log("window: icon font not found");

    applyTheme();
    if (m_opt.gallery)
        buildUi();
    else
        m_root = std::make_shared<Widget>();
    UiaInit(this);
    ShowWindow(m_hwnd, SW_SHOW);
    if (m_opt.topmost) SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    onSize();
    vw::Log("window: ready, dpi {:.0f}, {} renderer", m_dpi, m_gfx.software() ? "software" : "GPU");

    SetTimer(m_hwnd, kTimerTick, 33, nullptr);
    m_lastTick = NowMs();
    if (m_opt.autotestSeconds > 0) SetTimer(m_hwnd, kTimerStart, 1500, nullptr);
    if (m_opt.idletest) {
        SetTimer(m_hwnd, kTimerStart, 1500, nullptr);  // measure after the start-up work has settled
    }
    return true;
}

bool Window::setFileDropHandler(std::function<void(const std::vector<std::wstring>& paths)> handler) {
    if (m_hwnd == nullptr) return false;
    if (m_dropTarget != nullptr) {
        RevokeDragDrop(m_hwnd);
        m_dropTarget.Reset();
    }
    if (!handler) return true;  // no handler: the window no longer accepts drops
    auto target = Microsoft::WRL::Make<FileDropTarget>(m_hwnd, std::move(handler));
    if (target == nullptr) return false;
    const HRESULT registered = RegisterDragDrop(m_hwnd, target.Get());
    if (FAILED(registered)) {
        vw::Log("window: RegisterDragDrop failed (0x{:08X})", static_cast<unsigned long>(registered));
        return false;
    }
    m_dropTarget = std::move(target);
    return true;
}

void Window::applyTheme() {
    m_systemDark = SystemPrefersDark();  // remembered so a settings broadcast can tell whether it changed
    int appearance = m_opt.theme;        // command-line override (1 light, 2 dark)
    bool oled = false;
    ColorKind kind = ColorKind::Default;
    Color custom{};
    if (HasCtl()) {
        const vw::Settings& st = Ctl().user.settings;
        if (appearance == 0) {
            appearance = st.appearance;
            if (appearance != 0 && appearance != 1) appearance = 2;
        }
        bool const dk = appearance == 2 || (appearance == 0 && m_systemDark);
        int const mode = dk ? 1 : 0;
        oled = st.oled;
        kind = static_cast<ColorKind>(st.colorKind[mode]);
        custom = Color{.r = st.customRgb[mode][0], .g = st.customRgb[mode][1], .b = st.customRgb[mode][2], .a = 1};
    }
    bool dark = appearance == 2 || (appearance == 0 && m_systemDark);
    Palette pal = BuildPalette(dark, oled, kind, custom);
    HIGHCONTRASTW hc{.cbSize = sizeof(hc)};
    if ((SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) != 0) &&
        ((hc.dwFlags & HCF_HIGHCONTRASTON) != 0u)) {
        // Windows high-contrast theme: the system's own colours, plain and strong
        auto const sys = [](int idx) {
            DWORD const c = GetSysColor(idx);
            return Color{.r = GetRValue(c) / 255.0f, .g = GetGValue(c) / 255.0f, .b = GetBValue(c) / 255.0f, .a = 1};
        };
        const Color bg = sys(COLOR_WINDOW), fg = sys(COLOR_WINDOWTEXT), hi = sys(COLOR_HIGHLIGHT),
                    hit = sys(COLOR_HIGHLIGHTTEXT);
        pal.dark = Luminance(bg) < 0.5f;
        pal.bg = pal.surface = pal.container = bg;
        pal.high = pal.highest = Mix(bg, fg, 0.12f);
        pal.text = fg;
        pal.textDim = sys(COLOR_GRAYTEXT);
        pal.outline = pal.outlineVar = fg;
        pal.primary = pal.secondary = pal.tertiary = hi;
        pal.onPrimary = pal.onSecondary = pal.onTertiary = hit;
        pal.primarySoft = WithAlpha(hi, 0.35f);
        pal.primaryFaint = WithAlpha(hi, 0.18f);
        pal.hover = WithAlpha(fg, 0.12f);
        pal.pressed = WithAlpha(fg, 0.2f);
        dark = pal.dark;
    }
    SetPalette(pal);
    BOOL d = static_cast<BOOL>(dark);
    DwmSetWindowAttribute(m_hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &d, sizeof(d));
    m_dirty = true;
}

}  // namespace cr
