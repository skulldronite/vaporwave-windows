#include "core/Anim.h"
#include "core/App.h"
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
#include <cstddef>
#include <cstdio>
#include <format>
#include <limits>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

// ------------------------------------------------------------------------------------------------ frame loop
int Window::run() {
    MSG const msg{};
    bool quit = false;
    while (!quit) {
        bool const want = (m_dirty || m_layoutDirty || m_animating) && (IsIconic(m_hwnd) == 0);
        if (want) {
            HANDLE h = m_gfx.frameWaitable();
            DWORD const r = MsgWaitForMultipleObjectsEx(1, &h, 1000, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            pump(quit);
            if (quit) break;
            if (r == WAIT_OBJECT_0 || r == WAIT_TIMEOUT) render();
        } else {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, INFINITE,
                                      QS_ALLINPUT);  // nothing to draw: sleep until something happens
            pump(quit);
        }
    }
    return static_cast<int>(msg.wParam);
}

void Window::pump(bool& quit) {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE) != 0) {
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
    const auto [w, h] = clientSize();
    if (!m_root) return;
    m_root->measure(Size{.w = w, .h = h});
    m_root->arrange(Rect{.x = 0, .y = 0, .w = w, .h = h});
    // Popups must keep their content and buttons inside the window after a resize or DPI change too.
    for (auto const& popup : m_popups) {
        Size const size = popup->w->desired(Size{.w = w, .h = h});
        Rect const old = popup->w->bounds();
        float const x = popup->modal ? (w - size.w) / 2 : old.x;
        float const y = popup->modal ? (h - size.h) / 2 - 20 : old.y;
        popup->w->arrange(Rect{.x = std::clamp(x, 8.0f, std::max(8.0f, w - size.w - 8)),
                               .y = std::clamp(y, 8.0f, std::max(8.0f, h - size.h - 8)),
                               .w = size.w,
                               .h = size.h});
    }
    for (auto& e : m_edits)
        e.second->place();
}

void Window::render() {
    if (!m_root || (IsIconic(m_hwnd) != 0)) return;
    double const now = NowMs();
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
        const auto [winW, winH] = clientSize();
        for (size_t i = m_closing.size(); i-- > 0;)
            if (!m_closing[i]->appear.moving()) {
                m_dead.push_back(m_closing[i]);
                m_closing.erase(m_closing.begin() + static_cast<std::ptrdiff_t>(i));
            }
        std::vector<std::shared_ptr<Popup>> shown = m_closing;
        shown.insert(shown.end(), m_popups.begin(), m_popups.end());
        for (auto const& pp : shown) {
            float const a = pp->appear.value();
            if (pp->modal)
                p.fillRect(Rect{.x = 0, .y = 0, .w = winW, .h = winH}, WithAlpha(Pal().scrim, Pal().scrim.a * a));
            Rect const b = pp->w->bounds();
            for (int layer = 3; layer >= 1; --layer) {  // soft shadow: three widening translucent rounded rectangles
                const auto k = static_cast<float>(layer);
                p.fillRound(Rect{.x = b.x - k * 3, .y = b.y - k * 2 + 4, .w = b.w + k * 6, .h = b.h + k * 6},
                            22 + k * 3, Color{.r = 0, .g = 0, .b = 0, .a = 0.05f * a});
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
            auto const l = m_text.layout(m_toastText, ts, 600);
            DWRITE_TEXT_METRICS tm{};
            l->GetMetrics(&tm);
            const float a = m_toast.value(), w = tm.widthIncludingTrailingWhitespace + 40, h = 44;
            Rect const b{.x = (winW - w) / 2, .y = winH - 90 + (1 - a) * 16, .w = w, .h = h};
            p.fillRound(Rect{.x = b.x - 2, .y = b.y + 3, .w = b.w + 4, .h = b.h + 4}, 24,
                        Color{.r = 0, .g = 0, .b = 0, .a = 0.18f * a});
            p.fillRound(b, 22, WithAlpha(Pal().highest, a));
            p.drawText(l.Get(), Point{.x = b.x + 20, .y = b.y + (h - tm.height) / 2}, WithAlpha(Pal().text, a));
        }
        if (m_tip) {
            float const a = m_tip->appear.value();
            Rect const b = m_tip->w->bounds();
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
            const auto buf = std::format(L"{} frames in the last second", m_frameTimes.size());
            TextStyle s;
            s.size = 12;
            s.trim = false;
            auto const l = m_text.layout(buf, s, 400);
            p.drawText(l.Get(), Point{.x = 12, .y = clientSize().h - 26}, Pal().textDim);
        }
    }
    m_gfx.end();
    // Layout and scrolling can move a different item under a stationary pointer.
    if (m_trackingClient && m_capture == nullptr) {
        Widget* const under = topWidgetAt(m_lastPointer);
        if (under != m_hover) {
            hideTip();
            setHover(under);
        }
    }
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

}  // namespace cr
