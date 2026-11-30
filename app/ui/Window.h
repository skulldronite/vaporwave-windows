#pragma once
// The application window: a Win32 window with our own title bar, the graphics device, the widget tree, input routing,
// focus, DPI, and the frame loop. The loop only draws while something is animating or changed; otherwise the thread
// sleeps (0 % CPU).
#include "gfx/Gfx.h"
#include "gfx/Text.h"
#include "ui/Automation.h"
#include "ui/Caption.h"
#include "ui/Widget.h"

#include <string>
#include <unordered_map>

namespace cr {

struct WindowOptions {
    std::wstring title = L"Vaporwave";
    int width = 1280, height = 800;  // in DIPs
    int theme = 0;                   // 0 system, 1 light, 2 dark
    int page = 0;                    // 0 basics, 1 grid, 2 list
    bool noLeave = false;            // tests only: posted mouse messages must not be followed by a 'pointer left'
    bool topmost = false;            // tests only: keep the window above others so a screen capture sees only it
    bool warp = false;               // force the software renderer (tests the fallback used when there is no GPU)
    bool gallery = false;            // the phase-1 widget gallery instead of the app
    bool hud = false;                // frame counter in the corner
    double autotestSeconds = 0;      // > 0: run a moving-bar animation that long, log its time span, quit
    bool idletest = false;           // measure the CPU used by an idle open window, log it, quit
    std::wstring out = L"cr_result.txt";
};

class Window : public Host, public UiaHost {
public:
    bool create(HINSTANCE inst, const WindowOptions& opt);
    int run();
    void setRoot(std::shared_ptr<Widget> root);
    std::function<bool(UINT msg, WPARAM w, LPARAM l, LRESULT& result)>
        onMessage;  // first look at every window message (platform integration)
    std::function<void(double dt)>
        onTick;  // about 30 times a second, from a timer (the controller and the visible state)
    std::function<bool(const KeyEvent&)> onKey;  // keys the focused widget did not use (shortcuts)
    double tickInterval = 33;                    // ms

    // Host
    void requestFrame() override { m_dirty = true; }
    void requestLayout() override {
        m_dirty = true;
        m_layoutDirty = true;
    }
    void setFocus(Widget* w) override;
    Widget* focus() const override { return m_focus; }
    bool focusVisible() const override { return m_kbFocus; }
    void capture(Widget* w) override;
    void forget(Widget* w) override;
    void setCursor(LPCWSTR c) override { m_cursor = c; }
    float scale() const override { return m_dpi / 96.0f; }
    bool maximized() const override { return m_hwnd && IsZoomed(m_hwnd); }
    void sysCommand(int sc) override { PostMessageW(m_hwnd, WM_SYSCOMMAND, (WPARAM)sc, 0); }
    Gfx& gfx() override { return m_gfx; }
    // UiaHost
    HWND uiaHwnd() const override { return m_hwnd; }
    Widget* uiaRoot() const override { return m_root.get(); }
    std::vector<Widget*> uiaPopups() const override {
        std::vector<Widget*> v;
        for (auto& p : m_popups)
            v.push_back(p->w.get());
        return v;
    }
    float uiaScale() const override { return m_dpi / 96.0f; }
    Widget* uiaFocus() const override { return m_focus; }
    TextEngine& text() override { return m_text; }
    ImageCache& images() override { return m_images; }
    void showPopup(std::shared_ptr<Widget> w, Point at, bool modal) override;
    void closePopups() override;
    void showToast(const std::wstring& text) override;
    void applyTheme() override;
    Widget* topWidgetAt(Point dip) override {
        if (!m_popups.empty()) {
            for (size_t i = m_popups.size(); i-- > 0;) {
                Rect b = m_popups[i]->w->bounds();
                if (b.contains(dip)) return m_popups[i]->w->hitTest(Point{dip.x - b.x, dip.y - b.y});
            }
            return nullptr;
        }
        return m_root ? m_root->hitTest(dip) : nullptr;
    }
    void defer(std::function<void()> fn) override {
        m_deferred.push_back(std::move(fn));
        requestFrame();
    }
    HWND hwnd() const override { return m_hwnd; }
    void moveFocus(bool back) override {
        m_kbFocus = true;
        focusNext(back);
    }
    void registerEdit(HWND e, TextInput* t) override { m_edits[e] = t; }
    void unregisterEdit(HWND e) override { m_edits.erase(e); }

private:
    static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT handle(HWND h, UINT m, WPARAM w, LPARAM l);
    void buildUi();
    void layout();
    void render();
    void onSize();
    void pump(bool& quit);
    void setHover(Widget* w);
    void pointerEvent(PointerEvent::Type t, Point winPx, int button, float wheel = 0);
    void focusNext(bool back);
    int hitCode(POINT clientPx);
    void finishAutotest();

    HWND m_hwnd = nullptr;
    WindowOptions m_opt;
    Gfx m_gfx;
    TextEngine m_text;
    ImageCache m_images;
    std::shared_ptr<Widget> m_root;
    std::vector<std::function<void()>> m_deferred;
    // the hovered widget and its ancestors (like CSS :hover): a row stays lit while the pointer is over its labels
    std::vector<Widget*> m_hoverChain;
    Widget *m_hover = nullptr, *m_capture = nullptr, *m_focus = nullptr, *m_ncPressed = nullptr;
    LPCWSTR m_cursor = IDC_ARROW;
    float m_dpi = 96;
    bool m_kbFocus = false;
    bool m_dirty = true, m_layoutDirty = true, m_animating = false, m_inSizeLoop = false, m_trackingNc = false,
         m_trackingClient = false;
    uint32_t m_gfxGen = 0;
    std::vector<double> m_frameTimes;  // for the HUD
    std::shared_ptr<class BenchBar> m_bench;
    std::vector<std::shared_ptr<Widget>> m_pages;
    std::vector<std::shared_ptr<Button>> m_tabs;
    int m_page = 0;
    void showPage(int i);
    struct Popup {
        std::shared_ptr<Widget> w;
        bool modal = false;
        Widget* prevFocus = nullptr;
        AnimatedFloat appear{0};
    };
    std::vector<std::shared_ptr<Popup>> m_popups, m_dead, m_closing;  // m_closing: fading out, no longer taking input
    std::unordered_map<HWND, class TextInput*> m_edits;
    std::shared_ptr<Popup> m_tip;  // the tooltip, drawn above everything and never hit-tested
    Point m_lastPointer;           // window DIPs
    std::wstring m_toastText;
    double m_toastUntil = 0;
    AnimatedFloat m_toast{0};
    void hideTip();
    void showTip();
    Widget* tipSource(Widget* w);
    double m_autotestT0 = 0;
    double m_lastTick = 0;
    double m_cpu0Ms = 0, m_wallStart = 0;
    friend class BenchBar;
};

}  // namespace cr
