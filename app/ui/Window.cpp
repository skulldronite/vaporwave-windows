#include "ui/Window.h"

#include "core/Anim.h"
#include "core/App.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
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

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

namespace {
const wchar_t* kClass = L"VaporwaveCRWindow";
constexpr UINT_PTR kTimerStart = 1, kTimerStop = 2, kTimerIdleEnd = 3, kTimerTip = 4, kTimerToast = 5, kTimerTick = 6;

// a thin bar that sweeps back and forth while "running"; it exists to exercise the frame loop (continuous frames while
// it runs, none when it stops)
struct BenchBarImpl;
}  // namespace

class BenchBar : public Widget {
public:
    BenchBar() {
        width = 560;
        height = 14;
        a11y.role = Role::Slider;
        a11y.name = L"Animation test";
    }
    void paint(Painter& p) override {
        Rect r = localBounds();
        p.fillRound(r, r.h / 2, Pal().highest);
        float t = 0;
        if (running) {
            double ms = FrameTimeMs() - t0;
            float ph = (float)std::fmod(ms / 1400.0, 2.0);
            t = ph < 1 ? ph : 2 - ph;
        }
        float w = 90;
        p.fillRound(Rect{(r.w - w) * t, 0, w, r.h}, r.h / 2, Pal().primary);
        if (running) invalidate();  // keep drawing frames for as long as it runs
    }
    bool running = false;
    double t0 = 0;
};

static double ProcCpuMs() {
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return (((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) +
            ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime)) /
           10000.0;
}

// ------------------------------------------------------------------------------------------------ setup
bool Window::create(HINSTANCE inst, const WindowOptions& opt) {
    m_opt = opt;
    SetHost(this);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = Proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClass;
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
    RegisterClassExW(&wc);

    // size in DIPs -> pixels on the monitor the window will open on
    POINT pt{0, 0};
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    UINT dx = 96, dy = 96;
    GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy);
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    int w = MulDiv(opt.width, dx, 96), h = MulDiv(opt.height, dx, 96);
    w = std::min<int>(w, mi.rcWork.right - mi.rcWork.left - 40);
    h = std::min<int>(h, mi.rcWork.bottom - mi.rcWork.top - 40);
    int x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2,
        y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2;
    m_hwnd =
        CreateWindowExW(0, kClass, opt.title.c_str(), WS_OVERLAPPEDWINDOW, x, y, w, h, nullptr, nullptr, inst, this);
    if (!m_hwnd) return false;
    DragAcceptFiles(m_hwnd, TRUE);
    m_dpi = (float)GetDpiForWindow(m_hwnd);

    MARGINS m{0, 0, 1, 0};  // keeps the window shadow although the frame is ours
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
    vw::Log("window: ready, dpi %.0f, %s renderer", m_dpi, m_gfx.software() ? "software" : "GPU");

    SetTimer(m_hwnd, kTimerTick, 33, nullptr);
    m_lastTick = NowMs();
    if (m_opt.autotestSeconds > 0) SetTimer(m_hwnd, kTimerStart, 1500, nullptr);
    if (m_opt.idletest) {
        SetTimer(m_hwnd, kTimerStart, 1500, nullptr);  // measure after the start-up work has settled
    }
    return true;
}

void Window::applyTheme() {
    int appearance = m_opt.theme;  // command-line override (1 light, 2 dark)
    bool oled = false;
    ColorKind kind = ColorKind::Default;
    Color custom{};
    if (HasCtl()) {
        const vw::Settings& st = Ctl().user.settings;
        if (appearance == 0) appearance = st.appearance == 0 ? 0 : st.appearance == 1 ? 1 : 2;
        bool dk = appearance == 2 || (appearance == 0 && SystemPrefersDark());
        int mode = dk ? 1 : 0;
        oled = st.oled;
        kind = (ColorKind)st.colorKind[mode];
        custom = Color{st.customRgb[mode][0], st.customRgb[mode][1], st.customRgb[mode][2], 1};
    }
    bool dark = appearance == 2 || (appearance == 0 && SystemPrefersDark());
    Palette pal = BuildPalette(dark, oled, kind, custom);
    HIGHCONTRASTW hc{sizeof(hc)};
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON)) {
        // Windows high-contrast theme: the system's own colours, plain and strong
        auto sys = [](int idx) {
            DWORD c = GetSysColor(idx);
            return Color{GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, 1};
        };
        Color bg = sys(COLOR_WINDOW), fg = sys(COLOR_WINDOWTEXT), hi = sys(COLOR_HIGHLIGHT),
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
    BOOL d = dark;
    DwmSetWindowAttribute(m_hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &d, sizeof(d));
    m_dirty = true;
}

// a stand-in "cover": a colourful radial pattern, decoded on a worker thread like a real file would be
static DecodedImage ProceduralCover(int i) {
    DecodedImage img;
    img.width = img.height = 256;
    img.bgra.resize(256 * 256 * 4);
    float hue = (i * 37 % 360) / 360.0f;
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x) {
            float d = std::sqrt((float)((x - 128) * (x - 128) + (y - 128) * (y - 128))) / 180.0f;
            float r = 0.5f + 0.5f * std::sin(6.28f * (hue + d)), g = 0.5f + 0.5f * std::sin(6.28f * (hue + d + 0.33f)),
                  b = 0.5f + 0.5f * std::sin(6.28f * (hue + d + 0.66f));
            uint8_t* px = &img.bgra[((size_t)y * 256 + x) * 4];
            px[0] = (uint8_t)(b * 255);
            px[1] = (uint8_t)(g * 255);
            px[2] = (uint8_t)(r * 255);
            px[3] = 255;
        }
    return img;
}
static ItemData MakeItem(int i) {
    ItemData d;
    wchar_t buf[96];
    swprintf_s(buf, L"Song title number %d (feat. Somebody)", i);
    d.title = buf;
    swprintf_s(buf, L"Artist %d, Another Artist", i % 97);
    d.subtitle = buf;
    swprintf_s(buf, L"Album name %d (Deluxe Edition)", i % 211);
    d.extra = buf;
    swprintf_s(buf, L"%d:%02d", 2 + i % 4, i % 60);
    d.duration = buf;
    int k = i % 300;
    d.imageKey = "demo" + std::to_string(k);
    d.imageLoader = [k] { return ProceduralCover(k); };
    return d;
}

void Window::showPage(int i) {
    m_page = i;
    for (size_t k = 0; k < m_pages.size(); ++k)
        m_pages[k]->visible = (int)k == i;
    for (size_t k = 0; k < m_tabs.size(); ++k)
        m_tabs[k]->filled = (int)k == i;
    requestLayout();
    UiaStructureChanged();
}

void Window::buildUi() {
    auto root = std::make_shared<Stack>(true);
    root->cross = Align::Stretch;
    root->a11y.role = Role::Window;
    root->a11y.name = m_opt.title;
    root->add(std::make_shared<CaptionBar>(L"Vaporwave"));

    // tabs of the phase-1 gallery
    auto bar = std::make_shared<Stack>(false);
    bar->padding = Insets(16, 8);
    bar->spacing = 8;
    bar->fill = true;
    const wchar_t* names[] = {L"Basics", L"Cover grid", L"Track list", L"Controls"};
    for (int i = 0; i < 4; ++i) {
        auto b = std::make_shared<Button>(names[i], [this, i] { showPage(i); }, false);
        m_tabs.push_back(b);
        bar->add(b);
    }
    root->add(bar);

    auto host = std::make_shared<Widget>();  // the pages sit on top of each other; one is visible
    host->flex = 1;

    // ---- page 0: basics
    auto body = std::make_shared<Stack>(true);
    body->cross = Align::Center;
    body->centerMain = true;
    body->spacing = 14;
    body->fill = true;

    TextStyle big;
    big.size = 46;
    big.weight = 700;
    big.family = L"Segoe UI Variable Display";
    big.trim = false;
    body->add(std::make_shared<Label>(L"Vaporwave", big));
    TextStyle sub;
    sub.size = 15;
    sub.trim = false;
    body->add(std::make_shared<Label>(L"Custom renderer  -  widget kit", sub, true));

    auto row = std::make_shared<Stack>(false);
    row->spacing = 12;
    row->margin = Insets(0, 14, 0, 0);
    row->add(std::make_shared<Button>(L"Toggle theme", [this] {
        m_opt.theme = Pal().dark ? 1 : 2;
        applyTheme();
        requestFrame();
    }));
    m_bench = std::make_shared<BenchBar>();
    row->add(std::make_shared<Button>(
        L"Run animation test",
        [this] {
            m_bench->running = !m_bench->running;
            m_bench->t0 = NowMs();
            requestFrame();
        },
        true));
    body->add(row);
    m_bench->margin = Insets(0, 16, 0, 0);
    body->add(m_bench);

    TextStyle hint;
    hint.size = 12.5f;
    hint.trim = false;
    auto note = std::make_shared<Label>(L"Idle: no frames are drawn and the process uses no CPU. Tab moves the focus.",
                                        hint, true);
    note->margin = Insets(0, 18, 0, 0);
    body->add(note);
    host->add(body);
    m_pages.push_back(body);

    // ---- page 1: a grid of 1663 cards
    {
        auto items = std::make_shared<VirtualItems>();
        items->grid = true;
        items->cellWidth = 190;
        items->itemHeight = 255;
        items->gapX = 6;
        items->gapY = 6;
        items->padding = Insets(20, 12, 8, 24);
        items->create = [] { return std::make_shared<CoverCard>(); };
        items->bind = [](Widget& w, int i) { static_cast<CoverCard&>(w).setData(MakeItem(i)); };
        items->setCount(1663);
        auto sv = std::make_shared<ScrollView>();
        sv->setContent(items);
        sv->a11y.role = Role::List;
        sv->a11y.name = L"Albums";
        host->add(sv);
        m_pages.push_back(sv);
    }
    // ---- page 2: a list of 1663 tracks
    {
        auto items = std::make_shared<VirtualItems>();
        items->itemHeight = 56;
        items->gapY = 2;
        items->padding = Insets(16, 8, 8, 16);
        items->create = [] { return std::make_shared<TrackRow>(); };
        items->bind = [](Widget& w, int i) { static_cast<TrackRow&>(w).setData(MakeItem(i), i % 3 == 0); };
        items->setCount(1663);
        auto sv = std::make_shared<ScrollView>();
        sv->setContent(items);
        sv->a11y.role = Role::List;
        sv->a11y.name = L"Tracks";
        host->add(sv);
        m_pages.push_back(sv);
    }
    // ---- page 3: the controls
    {
        auto col = std::make_shared<Stack>(true);
        col->padding = Insets(40, 30);
        col->spacing = 22;
        col->fill = true;
        TextStyle h1;
        h1.size = 26;
        h1.weight = 700;
        h1.trim = false;
        col->add(std::make_shared<Label>(L"Controls", h1));

        TextStyle lab;
        lab.size = 14;
        lab.trim = false;
        auto sliderRow = std::make_shared<Stack>(false);
        sliderRow->spacing = 16;
        sliderRow->cross = Align::Center;
        auto sl = std::make_shared<Slider>();
        sl->width = 420;
        sl->a11y.name = L"Volume";
        sl->alwaysShowThumb = true;
        sl->setValue(0.6f);
        auto val = std::make_shared<Label>(L"60 %", lab, true);
        val->width = 60;
        sl->onChange = [val](float v, bool) {
            wchar_t b[32];
            swprintf_s(b, L"%d %%", (int)std::lround(v * 100));
            val->setTextNoLayout(b);
        };
        sliderRow->add(std::make_shared<Label>(L"Volume", lab));
        sliderRow->add(sl);
        sliderRow->add(val);
        col->add(sliderRow);

        auto swRow = std::make_shared<Stack>(false);
        swRow->spacing = 16;
        swRow->cross = Align::Center;
        auto sw = std::make_shared<Switch>(true);
        sw->a11y.name = L"Dark theme";
        sw->onChange = [this](bool on) {
            m_opt.theme = on ? 2 : 1;
            applyTheme();
            requestFrame();
        };
        swRow->add(std::make_shared<Label>(L"Dark theme", lab));
        swRow->add(sw);
        col->add(swRow);

        auto search = std::make_shared<TextInput>(L"Search songs, artists or albums");
        search->width = 520;
        TextStyle one = lab;
        one.trim = true;
        auto typed = std::make_shared<Label>(L"Typed: (nothing)", one, true);
        typed->width = 520;
        search->onChange = [typed](const std::wstring& t) { typed->setTextNoLayout(L"Typed: " + t); };
        search->onSubmit = [](const std::wstring& t) { H()->showToast(L"Search: " + t); };
        col->add(search);
        col->add(typed);

        auto btns = std::make_shared<Stack>(false);
        btns->spacing = 12;
        auto bMenu = std::make_shared<Button>(L"Open menu", nullptr, false);
        bMenu->tooltip = L"Shows a context menu";
        Button* bm = bMenu.get();
        bMenu->onClick = [bm] {
            Point at = bm->toWindow(Point{0, bm->bounds().h + 4});
            std::vector<MenuItem> items;
            items.push_back({L"Play next", L"\xE002", L"Ctrl+N", [] { H()->showToast(L"Play next"); }});
            items.push_back({L"Add to queue", L"\xE00E", L"", [] { H()->showToast(L"Added to the queue"); }});
            items.push_back({L"Add to playlist", L"\xE006", L"", [] { H()->showToast(L"Choose a playlist"); }});
            MenuItem sep;
            sep.separator = true;
            items.push_back(sep);
            MenuItem fav{L"Favourite", L"\xE00C", L"F", [] { H()->showToast(L"Favourited"); }};
            items.push_back(fav);
            MenuItem dis{L"Delete from library", L"", L"", nullptr, false, false};
            items.push_back(dis);
            ShowMenu(items, at);
        };
        btns->add(bMenu);
        auto bDlg = std::make_shared<Button>(
            L"Open dialog",
            [] {
                ShowDialog(
                    L"Remove playlist?",
                    L"This removes the playlist and its custom artwork. Your songs stay in the library.",
                    {{L"Cancel", false, nullptr}, {L"Remove", true, [] { H()->showToast(L"Playlist removed"); }}});
            },
            false);
        bDlg->tooltip = L"Shows a modal dialog";
        btns->add(bDlg);
        auto bToast =
            std::make_shared<Button>(L"Show toast", [] { H()->showToast(L"Saved to your favourites"); }, true);
        bToast->tooltip = L"Shows a short message at the bottom";
        btns->add(bToast);
        col->add(btns);

        TextStyle controlsHint;
        controlsHint.size = 12.5f;
        controlsHint.trim = false;
        col->add(std::make_shared<Label>(
            L"Hover a button for its tooltip. Menus and dialogs close with Esc or a click outside (dialogs: a button).",
            controlsHint, true));
        host->add(col);
        m_pages.push_back(col);
    }
    root->add(host);
    m_root = root;
    showPage(m_opt.page);
}

// ------------------------------------------------------------------------------------------------ frame loop
int Window::run() {
    MSG msg{};
    bool quit = false;
    while (!quit) {
        bool want = (m_dirty || m_layoutDirty || m_animating) && !IsIconic(m_hwnd);
        if (want) {
            HANDLE h = m_gfx.frameWaitable();
            DWORD r = MsgWaitForMultipleObjectsEx(1, &h, 1000, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            pump(quit);
            if (quit) break;
            if (r == WAIT_OBJECT_0 || r == WAIT_TIMEOUT) render();
        } else {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, INFINITE,
                                      QS_ALLINPUT);  // nothing to draw: sleep until something happens
            pump(quit);
        }
    }
    return (int)msg.wParam;
}

void Window::pump(bool& quit) {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            quit = true;
            return;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_dead.clear();
}

void Window::setRoot(std::shared_ptr<Widget> root) {
    m_root = std::move(root);
    m_hover = m_capture = nullptr;
    m_hoverChain.clear();
    setFocus(nullptr);
    requestLayout();
    UiaStructureChanged();
}

void Window::layout() {
    m_layoutDirty = false;
    float s = scale();
    float w = m_gfx.width() / s, h = m_gfx.height() / s;
    if (!m_root) return;
    m_root->measure(Size{w, h});
    m_root->arrange(Rect{0, 0, w, h});
    for (auto& e : m_edits)
        e.second->place();
}

void Window::render() {
    if (!m_root || IsIconic(m_hwnd)) return;
    double now = NowMs();
    Animator::I().setFrameTime(now);
    if (m_gfx.generation() != m_gfxGen) {
        m_gfxGen = m_gfx.generation();
        m_text.gfxChanged();
        m_images.gfxChanged();
    }
    if (m_layoutDirty) layout();
    m_dirty = false;
    if (!m_gfx.begin(m_dpi)) return;
    {
        Painter p(m_gfx.dc(), &m_text);
        p.clear(Pal().bg);
        m_root->paint(p);
        float winW = m_gfx.width() / scale(), winH = m_gfx.height() / scale();
        for (size_t i = m_closing.size(); i-- > 0;)
            if (!m_closing[i]->appear.moving()) {
                m_dead.push_back(m_closing[i]);
                m_closing.erase(m_closing.begin() + i);
            }
        std::vector<std::shared_ptr<Popup>> shown = m_closing;
        shown.insert(shown.end(), m_popups.begin(), m_popups.end());
        for (auto& pp : shown) {
            float a = pp->appear.value();
            if (pp->modal) p.fillRect(Rect{0, 0, winW, winH}, WithAlpha(Pal().scrim, Pal().scrim.a * a));
            Rect b = pp->w->bounds();
            for (int layer = 3; layer >= 1; --layer) {  // soft shadow: three widening translucent rounded rectangles
                const auto k = static_cast<float>(layer);
                p.fillRound(Rect{b.x - k * 3, b.y - k * 2 + 4, b.w + k * 6, b.h + k * 6}, 22 + k * 3,
                            Color{0, 0, 0, 0.05f * a});
            }
            p.save();
            p.translate(b.x, b.y + (1 - a) * 8);
            p.pushOpacity(a);
            pp->w->paint(p);
            p.popOpacity();
            p.restore();
        }
        if (m_toast.value() > 0.01f && !m_toastText.empty()) {
            TextStyle ts;
            ts.size = 14;
            ts.trim = false;
            auto l = m_text.layout(m_toastText, ts, 600);
            DWRITE_TEXT_METRICS tm{};
            l->GetMetrics(&tm);
            float a = m_toast.value(), w = tm.widthIncludingTrailingWhitespace + 40, h = 44;
            Rect b{(winW - w) / 2, winH - 90 + (1 - a) * 16, w, h};
            p.fillRound(Rect{b.x - 2, b.y + 3, b.w + 4, b.h + 4}, 24, Color{0, 0, 0, 0.18f * a});
            p.fillRound(b, 22, WithAlpha(Pal().highest, a));
            p.drawText(l.Get(), Point{b.x + 20, b.y + (h - tm.height) / 2}, WithAlpha(Pal().text, a));
        }
        if (m_tip) {
            float a = m_tip->appear.value();
            Rect b = m_tip->w->bounds();
            p.save();
            p.translate(b.x, b.y);
            p.pushOpacity(a);
            m_tip->w->paint(p);
            p.popOpacity();
            p.restore();
        }
        if (m_opt.hud) {
            m_frameTimes.push_back(now);
            while (!m_frameTimes.empty() && now - m_frameTimes.front() > 1000)
                m_frameTimes.erase(m_frameTimes.begin());
            wchar_t buf[64];
            swprintf_s(buf, L"%zu frames in the last second", m_frameTimes.size());
            TextStyle s;
            s.size = 12;
            s.trim = false;
            auto l = m_text.layout(buf, s, 400);
            p.drawText(l.Get(), Point{12, m_gfx.height() / scale() - 26}, Pal().textDim);
        }
    }
    m_gfx.end();
    m_animating = Animator::I().tick();
    if (m_toast.value() > 0.01f && m_toastUntil > 0) {}
}

void Window::onSize() {
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    m_gfx.resize(rc.right - rc.left, rc.bottom - rc.top);
    m_layoutDirty = true;
    m_dirty = true;
}

// ------------------------------------------------------------------------------------------------ input
void Window::setFocus(Widget* w) {
    if (w == m_focus) return;
    if (!w || !dynamic_cast<TextInput*>(w)) {
        if (GetFocus() != m_hwnd && GetFocus() && m_edits.count(GetFocus())) SetFocus(m_hwnd);
    }
    Widget* old = m_focus;
    m_focus = w;
    if (old) old->focusChanged(false);
    if (m_focus) {
        m_focus->focusChanged(true);
        UiaFocusChanged(m_focus);
    }
    requestFrame();
}
void Window::capture(Widget* w) {
    m_capture = w;
    if (w)
        SetCapture(m_hwnd);
    else if (GetCapture() == m_hwnd)
        ReleaseCapture();
}
void Window::forget(Widget* w) {
    if (m_hover == w) m_hover = nullptr;
    m_hoverChain.erase(std::remove(m_hoverChain.begin(), m_hoverChain.end(), w), m_hoverChain.end());
    if (m_capture == w) m_capture = nullptr;
    if (m_focus == w) m_focus = nullptr;
    if (m_ncPressed == w) m_ncPressed = nullptr;
    for (auto& p : m_popups)
        if (p->prevFocus == w) p->prevFocus = nullptr;
}

static void CollectFocusable(Widget* w, std::vector<Widget*>& out) {
    if (!w->visible) return;
    if (w->focusable && w->a11y.enabled) out.push_back(w);
    for (auto& k : w->children())
        CollectFocusable(k.get(), out);
}
void Window::focusNext(bool back) {
    std::vector<Widget*> list;
    CollectFocusable(m_popups.empty() ? m_root.get() : m_popups.back()->w.get(), list);
    if (list.empty()) return;
    size_t i = 0;
    bool found = false;
    for (; i < list.size(); ++i)
        if (list[i] == m_focus) {
            found = true;
            break;
        }
    size_t n =
        found ? (back ? (i + list.size() - 1) % list.size() : (i + 1) % list.size()) : (back ? list.size() - 1 : 0);
    setFocus(list[n]);
}

// the widget under the pointer and all its ancestors count as hovered; enter / leave fire only for the ones that change
void Window::setHover(Widget* w) {
    std::vector<Widget*> now;
    for (Widget* x = w; x; x = x->parent())
        now.push_back(x);
    std::vector<Widget*> old = m_hoverChain;
    m_hover = w;
    m_hoverChain = now;
    for (Widget* x : old)
        if (std::find(now.begin(), now.end(), x) == now.end()) x->hover(false);  // inner to outer
    for (size_t i = now.size(); i-- > 0;)
        if (std::find(old.begin(), old.end(), now[i]) == old.end()) now[i]->hover(true);  // outer to inner
}

void Window::pointerEvent(PointerEvent::Type t, Point px, int button, float wheel) {
    if (!m_root) return;
    float s = scale();
    Point dip{px.x / s, px.y / s};
    m_lastPointer = dip;
    // popups sit above the page: input goes to the topmost one under the pointer; a click outside closes a non-modal
    // popup
    auto pick = [&](Point d) -> Widget* {
        for (size_t i = m_popups.size(); i-- > 0;) {
            Rect b = m_popups[i]->w->bounds();
            if (b.contains(d)) return m_popups[i]->w->hitTest(Point{d.x - b.x, d.y - b.y});
        }
        return nullptr;
    };
    auto under = [&](Point d) -> Widget* {
        if (!m_popups.empty()) return pick(d);
        return m_root->hitTest(d);
    };
    if (!m_popups.empty() && !m_capture && !pick(dip)) {
        if (t == PointerEvent::Down && !m_popups.back()->modal) closePopups();
        if (t == PointerEvent::Move || t == PointerEvent::Leave) {
            setHover(nullptr);
        }
        return;
    }
    if (t == PointerEvent::Down || t == PointerEvent::Wheel || t == PointerEvent::Leave) hideTip();
    Widget* target = m_capture ? m_capture : under(dip);
    if (t == PointerEvent::Move || t == PointerEvent::Leave) {
        Widget* want = t == PointerEvent::Leave ? nullptr : under(dip);
        if (want != m_hover) hideTip();
        if (want != m_hover && want) SetTimer(m_hwnd, kTimerTip, 550, nullptr);
        if (!want) KillTimer(m_hwnd, kTimerTip);
        if (want != m_hover) {
            setHover(want);
            if (!m_hover) m_cursor = IDC_ARROW;
        }
        if (t == PointerEvent::Leave) return;
    }
    PointerEvent e;
    e.type = t;
    e.button = button;
    e.wheel = wheel;
    e.shift = GetKeyState(VK_SHIFT) < 0;
    e.ctrl = GetKeyState(VK_CONTROL) < 0;
    for (Widget* w = target; w; w = w->parent()) {
        e.pos = w->toLocal(dip);
        if (w->pointer(e)) break;
    }
}

int Window::hitCode(POINT c) {
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    UINT dpi = (UINT)m_dpi;
    if (!IsZoomed(m_hwnd)) {
        int side = GetSystemMetricsForDpi(SM_CXFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
        int top = std::max(4, side - 2);
        bool L = c.x < side, R = c.x >= rc.right - side, T = c.y < top, B = c.y >= rc.bottom - side;
        if (T && L) return HTTOPLEFT;
        if (T && R) return HTTOPRIGHT;
        if (B && L) return HTBOTTOMLEFT;
        if (B && R) return HTBOTTOMRIGHT;
        if (L) return HTLEFT;
        if (R) return HTRIGHT;
        if (T) return HTTOP;
        if (B) return HTBOTTOM;
    }
    float s = scale();
    Point dip{c.x / s, c.y / s};
    if (m_root)
        if (Widget* w = m_root->hitTest(dip)) return w->ncHit(w->toLocal(dip));
    return HTCLIENT;
}

LRESULT CALLBACK Window::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Window* self = nullptr;
    if (m == WM_NCCREATE) {
        self = (Window*)((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->m_hwnd = h;
    } else
        self = (Window*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return self ? self->handle(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

static CaptionButton* CaptionButtonAt(Widget* root, Point dip) {
    Widget* w = root ? root->hitTest(dip) : nullptr;
    return dynamic_cast<CaptionButton*>(w);
}

LRESULT Window::handle(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (onMessage) {
        LRESULT r = 0;
        if (onMessage(m, w, l, r)) return r;
    }
    switch (m) {
    case WM_NCCALCSIZE:
        if (w) {  // our title bar: the client area is the whole window
            auto* p = (NCCALCSIZE_PARAMS*)l;
            if (IsZoomed(h)) {  // a maximised window extends past the screen edge by its frame
                UINT dpi = GetDpiForWindow(h);
                int fx = GetSystemMetricsForDpi(SM_CXFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                int fy = GetSystemMetricsForDpi(SM_CYFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                p->rgrc[0].left += fx;
                p->rgrc[0].right -= fx;
                p->rgrc[0].top += fy;
                p->rgrc[0].bottom -= fy;
            }
            return 0;
        }
        break;
    case WM_NCHITTEST: {
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(h, &pt);
        return hitCode(pt);
    }
    case WM_GETOBJECT: {
        LRESULT r = UiaHandleGetObject(h, w, l);
        if (r) return r;
        break;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(h, &ps);
        EndPaint(h, &ps);
        m_dirty = true;
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto* mm = (MINMAXINFO*)l;
        mm->ptMinTrackSize.x = MulDiv(640, (int)m_dpi, 96);
        mm->ptMinTrackSize.y = MulDiv(420, (int)m_dpi, 96);
        return 0;
    }
    case WM_SIZE:
        if (w != SIZE_MINIMIZED && m_gfx.dc()) {
            onSize();
            render();  // draw during a live resize too (the modal size loop does not reach our loop)
        }
        return 0;
    case WM_DPICHANGED: {
        m_dpi = (float)HIWORD(w);
        auto* r = (RECT*)l;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        m_text.clear();
        requestLayout();
        return 0;
    }
    case WM_DISPLAYCHANGE:
        requestFrame();
        break;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, m_cursor));
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE:
        if (!m_trackingClient) {
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0};
            TrackMouseEvent(&t);
            m_trackingClient = true;
        }
        pointerEvent(PointerEvent::Move, Point{(float)GET_X_LPARAM(l), (float)GET_Y_LPARAM(l)}, 0);
        return 0;
    case WM_MOUSELEAVE:
        m_trackingClient = false;
        if (!m_opt.noLeave) pointerEvent(PointerEvent::Leave, Point{}, 0);
        return 0;
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONDOWN:
        m_kbFocus = false;
        pointerEvent(PointerEvent::Down, Point{(float)GET_X_LPARAM(l), (float)GET_Y_LPARAM(l)}, 1);
        return 0;
    case WM_LBUTTONUP:
        pointerEvent(PointerEvent::Up, Point{(float)GET_X_LPARAM(l), (float)GET_Y_LPARAM(l)}, 1);
        return 0;
    case WM_RBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
        pointerEvent(PointerEvent::Down, Point{(float)GET_X_LPARAM(l), (float)GET_Y_LPARAM(l)}, 2);
        return 0;
    case WM_RBUTTONUP:
        pointerEvent(PointerEvent::Up, Point{(float)GET_X_LPARAM(l), (float)GET_Y_LPARAM(l)}, 2);
        return 0;
    case WM_MOUSEWHEEL: {
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(h, &pt);
        pointerEvent(PointerEvent::Wheel, Point{(float)pt.x, (float)pt.y}, 0,
                     GET_WHEEL_DELTA_WPARAM(w) / (float)WHEEL_DELTA);
        return 0;
    }
    case WM_CAPTURECHANGED:
        m_capture = nullptr;
        break;
    // the caption buttons are non-client (so Windows 11 can show snap layouts on the maximise button); their hover and
    // clicks come here
    case WM_NCMOUSEMOVE: {
        if (!m_trackingNc) {
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE | TME_NONCLIENT, h, 0};
            TrackMouseEvent(&t);
            m_trackingNc = true;
        }
        POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(h, &pt);
        pointerEvent(PointerEvent::Move, Point{(float)pt.x, (float)pt.y}, 0);
        break;
    }
    case WM_NCMOUSELEAVE:
        m_trackingNc = false;
        pointerEvent(PointerEvent::Leave, Point{}, 0);
        break;
    case WM_NCLBUTTONDOWN:
        if (w == HTMINBUTTON || w == HTMAXBUTTON || w == HTCLOSE) {
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            ScreenToClient(h, &pt);
            float s = scale();
            if (CaptionButton* b = CaptionButtonAt(m_root.get(), Point{pt.x / s, pt.y / s})) {
                b->press(true);
                m_ncPressed = b;
            }
            return 0;
        }
        break;
    case WM_NCLBUTTONUP:
        if (w == HTMINBUTTON || w == HTMAXBUTTON || w == HTCLOSE) {
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            ScreenToClient(h, &pt);
            float s = scale();
            CaptionButton* b = CaptionButtonAt(m_root.get(), Point{pt.x / s, pt.y / s});
            if (m_ncPressed) static_cast<CaptionButton*>(m_ncPressed)->press(false);
            if (b && b == m_ncPressed) b->activate();
            m_ncPressed = nullptr;
            return 0;
        }
        break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
        KeyEvent e;
        e.vk = (UINT)w;
        e.shift = GetKeyState(VK_SHIFT) < 0;
        e.ctrl = GetKeyState(VK_CONTROL) < 0;
        e.alt = GetKeyState(VK_MENU) < 0;
        hideTip();
        if (e.vk == VK_ESCAPE && !m_popups.empty()) {
            closePopups();
            return 0;
        }
        if (e.vk == VK_TAB) {
            m_kbFocus = true;
            focusNext(e.shift);
            return 0;
        }
        if (e.vk == VK_SPACE || e.vk == VK_RETURN) m_kbFocus = true;
        if (m_focus && m_focus->key(e)) return 0;
        if (onKey && onKey(e)) return 0;
        break;
    }
    case WM_CHAR:
        if (m_focus && m_focus->character((wchar_t)w)) return 0;
        break;
    case WM_SETFOCUS:
        requestFrame();
        break;
    case WM_SETTINGCHANGE:
        if ((l && wcscmp((const wchar_t*)l, L"ImmersiveColorSet") == 0) || w == SPI_SETHIGHCONTRAST) applyTheme();
        break;
    case WM_TIMER:
        if (w == kTimerTip) {
            KillTimer(h, kTimerTip);
            showTip();
            return 0;
        }
        if (w == kTimerTick) {
            double now = NowMs();
            double dt = (now - m_lastTick) / 1000.0;
            m_lastTick = now;
            if (!m_deferred.empty()) {
                auto run = std::move(m_deferred);
                m_deferred.clear();
                for (auto& f : run)
                    f();
            }
            if (onTick) onTick(dt);
            return 0;
        }
        if (w == kTimerToast) {
            if (NowMs() >= m_toastUntil) {
                KillTimer(h, kTimerToast);
                m_toast.animateTo(0, 220);
                requestFrame();
            }
            return 0;
        }
        if (w == kTimerStart) {
            KillTimer(h, kTimerStart);
            if (m_opt.autotestSeconds > 0) {
                m_bench->running = true;
                m_bench->t0 = NowMs();
                m_autotestT0 = m_bench->t0;
                requestFrame();
                SetTimer(h, kTimerStop, (UINT)(m_opt.autotestSeconds * 1000), nullptr);
            } else if (m_opt.idletest) {
                m_cpu0Ms = ProcCpuMs();
                m_wallStart = NowMs();
                SetTimer(h, kTimerIdleEnd, 6000, nullptr);
            }
        } else if (w == kTimerStop) {
            KillTimer(h, kTimerStop);
            finishAutotest();
        } else if (w == kTimerIdleEnd) {
            KillTimer(h, kTimerIdleEnd);
            finishAutotest();
        }
        return 0;
    case WM_APP + 1:
        m_images.pump();
        requestFrame();
        return 0;
    case WM_WINDOWPOSCHANGED:
        for (auto& e : m_edits)
            e.second->place();
        break;  // the native text boxes float above the window
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        UiaShutdown();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void Window::showPopup(std::shared_ptr<Widget> w, Point at, bool modal) {
    hideTip();
    float winW = m_gfx.width() / scale(), winH = m_gfx.height() / scale();
    Size d = w->desired(Size{winW, winH});
    float x = at.x, y = at.y;
    if (at.x < 0) {
        x = (winW - d.w) / 2;
        y = (winH - d.h) / 2 - 20;
    } else if (y + d.h > winH - 8)
        y = std::max(8.0f, at.y - d.h);  // does not fit below: open upward
    x = std::clamp(x, 8.0f, std::max(8.0f, winW - d.w - 8));
    y = std::clamp(y, 8.0f, std::max(8.0f, winH - d.h - 8));
    w->arrange(Rect{x, y, d.w, d.h});
    for (auto& e : m_edits)
        e.second->place();
    auto p = std::make_shared<Popup>();
    p->w = w;
    p->modal = modal;
    p->prevFocus = m_focus;
    p->appear.animateTo(1, 140);
    m_popups.push_back(p);
    // a modal dialog takes the keyboard: its first button is focused
    if (modal) {
        std::vector<Widget*> f;
        CollectFocusable(w.get(), f);
        if (!f.empty()) {
            m_kbFocus = true;
            setFocus(f.back());
        }
    }
    requestFrame();
}

void Window::closePopups() {
    if (m_popups.empty()) return;
    Widget* restore = m_popups.front()->prevFocus;
    for (auto& p : m_popups) {
        p->appear.animateTo(0, 120);
        m_closing.push_back(p);
    }  // fades out; a popup's own button may be running this call, so it is destroyed later
    m_popups.clear();
    requestFrame();
    m_hover = nullptr;
    m_hoverChain.clear();
    setFocus(restore);
    requestFrame();
}

void Window::showToast(const std::wstring& text) {
    m_toastText = text;
    m_toastUntil = NowMs() + 2400;
    m_toast.animateTo(1, 180);
    SetTimer(m_hwnd, kTimerToast, 2400, nullptr);
    requestFrame();
}

Widget* Window::tipSource(Widget* w) {
    for (; w; w = w->parent())
        if (!w->tooltip.empty()) return w;
    return nullptr;
}
void Window::hideTip() {
    KillTimer(m_hwnd, kTimerTip);
    if (m_tip) {
        m_tip.reset();
        requestFrame();
    }
}
void Window::showTip() {
    Widget* src = tipSource(m_hover);
    if (!src || !m_popups.empty()) return;
    struct TipWidget : Widget {
        std::wstring text;
        Size measure(Size) override {
            TextStyle s;
            s.size = 12.5f;
            s.trim = false;
            auto m = H()->text().measure(text, s);
            return Size{std::ceil(m.widthIncludingTrailingWhitespace) + 24, std::ceil(m.height) + 14};
        }
        void paint(Painter& p) override {
            Rect r = localBounds();
            p.fillRound(r, 8, Pal().highest);
            p.strokeRound(r, 8, 1, WithAlpha(Pal().outlineVar, 0.8f));
            TextStyle s;
            s.size = 12.5f;
            s.trim = false;
            auto l = p.text().layout(text, s, r.w);
            p.drawText(l.Get(), Point{12, 7}, Pal().text);
        }
    };
    auto t = std::make_shared<TipWidget>();
    t->text = src->tooltip;
    t->a11y.role = Role::ToolTip;
    float winW = m_gfx.width() / scale(), winH = m_gfx.height() / scale();
    Size d = t->desired(Size{winW, winH});
    float x = std::clamp(m_lastPointer.x + 12, 4.0f, winW - d.w - 4), y = m_lastPointer.y + 22;
    if (y + d.h > winH - 4) y = m_lastPointer.y - d.h - 8;
    t->arrange(Rect{x, y, d.w, d.h});
    m_tip = std::make_shared<Popup>();
    m_tip->w = t;
    m_tip->appear.animateTo(1, 120);
    requestFrame();
}

void Window::finishAutotest() {
    const vw::OpenedFile out = vw::OpenFile(m_opt.out, L"a");
    if (out.file) {
        const char* renderer = m_gfx.software() ? "software" : "gpu";
        if (m_opt.idletest) {
            const double cpuMs = ProcCpuMs() - m_cpu0Ms;
            const double wallMs = NowMs() - m_wallStart;
            const double cpuPercent = wallMs > 0 ? 100.0 * cpuMs / wallMs : 0.0;
            static_cast<void>(std::fprintf(out.file.get(), "CR idle | idle cpu %.2f %% of one core over %.1f s | %s\n",
                                           cpuPercent, wallMs / 1000, renderer));
        } else {
            static_cast<void>(
                std::fprintf(out.file.get(), "CR autotest | %.3f | %.3f | %s\n", m_autotestT0, NowMs(), renderer));
        }
    } else {
        vw::Log("autotest: cannot write '%s': %s", vw::PathToUtf8(m_opt.out).c_str(),
                vw::ErrnoMessage(out.error).c_str());
    }
    DestroyWindow(m_hwnd);
}

}  // namespace cr
