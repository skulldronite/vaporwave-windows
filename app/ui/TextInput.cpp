#include "ui/TextInput.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>

#pragma comment(lib, "comctl32.lib")

namespace cr {

LRESULT CALLBACK EditProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) {
    auto* t = reinterpret_cast<TextInput*>(ref);
    if (m == WM_KEYDOWN) {
        if (w == VK_RETURN) {
            if (t->onSubmit) t->onSubmit(t->text());
            return 0;
        }
        if (w == VK_ESCAPE) {
            if (t->onEscape) t->onEscape();
            return 0;
        }
        if (w == VK_TAB) {
            H()->moveFocus(GetKeyState(VK_SHIFT) < 0);
            return 0;
        }
    }
    if (m == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE || w == VK_TAB)) return 0;  // no beep
    return DefSubclassProc(h, m, w, l);
}

LRESULT CALLBACK EditHostProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* t = reinterpret_cast<TextInput*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (t) {
        if (m == WM_CTLCOLOREDIT) return t->controlColors((HDC)w);
        if (m == WM_COMMAND && (HWND)l == t->m_edit) {
            t->notification(HIWORD(w));
            return 0;
        }
        if (m == WM_SIZE) {
            SetWindowPos(t->m_edit, nullptr, 0, 0, LOWORD(l), HIWORD(l), SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        if (m == WM_MOUSEACTIVATE) return MA_ACTIVATE;
    }
    if (m == WM_ERASEBKGND) return 1;
    return DefWindowProcW(h, m, w, l);
}

TextInput::TextInput(std::wstring placeholder) : m_placeholder(std::move(placeholder)) {
    focusable = true;
    height = 40;
    a11y.role = Role::Edit;
    a11y.name = m_placeholder;
}

TextInput::~TextInput() {
    if (m_host) {
        if (H()) H()->unregisterEdit(m_host);
        DestroyWindow(m_host);
    }  // takes the edit box with it
    if (m_font) DeleteObject(m_font);
    if (m_brush) DeleteObject(m_brush);
}

void TextInput::ensureEdit() {
    if (m_edit || !H()) return;
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = EditHostProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"VaporwaveEditHost";
        wc.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
        RegisterClassW(&wc);
        registered = true;
    }
    m_host = CreateWindowExW(WS_EX_TOOLWINDOW, L"VaporwaveEditHost", L"", WS_POPUP, 0, 0, 10, 10, H()->hwnd(), nullptr,
                             GetModuleHandleW(nullptr), nullptr);
    SetWindowLongPtrW(m_host, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    H()->registerEdit(m_host, this);
    m_edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT, 0, 0, 10, 10, m_host,
                             nullptr, GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(m_edit, EditProc, 1, reinterpret_cast<DWORD_PTR>(this));
    SendMessageW(m_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
}

bool TextInput::shown() const {
    for (const Widget* w = this; w; w = w->parent())
        if (!w->visible) return false;
    // covered by something drawn above it (the full-screen player, a menu): the native box floats above everything,
    // so it must hide
    Point c = toWindow(Point{m_bounds.w / 2, m_bounds.h / 2});
    Widget* top = H()->topWidgetAt(c);
    for (const Widget* w = top; w; w = w->parent())
        if (w == this) return true;
    return false;
}

void TextInput::place() {
    if (!m_edit) return;
    float s = H()->scale();
    if (m_fontScale != s) {  // the font follows the monitor's scale
        if (m_font) DeleteObject(m_font);
        m_font = CreateFontW(-(int)std::lround(14.5f * s), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                             L"Segoe UI Variable Text");
        SendMessageW(m_edit, WM_SETFONT, (WPARAM)m_font, TRUE);
        m_fontScale = s;
    }
    // an empty, unfocused field shows our own placeholder instead of the (opaque) native box
    bool needBox = m_focused || GetWindowTextLengthW(m_edit) > 0;
    m_lastShown = shown();
    if (!m_lastShown || IsIconic(H()->hwnd()) || !needBox) {
        ShowWindow(m_host, SW_HIDE);
        return;
    }
    float inset = searchIcon ? 44.0f : 16.0f;
    Point tl = toWindow(Point{inset, (m_bounds.h - 22) / 2});
    POINT pt{(LONG)std::lround(tl.x * s), (LONG)std::lround(tl.y * s)};
    ClientToScreen(H()->hwnd(), &pt);
    int w = (int)std::lround(std::max(10.0f, m_bounds.w - inset - 14) * s), h = (int)std::lround(22 * s);
    SetWindowPos(m_host, HWND_TOP, pt.x, pt.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

Size TextInput::measure(Size avail) {
    return Size{avail.w, 40};
}

void TextInput::arrange(Rect r) {
    Widget::arrange(r);
    ensureEdit();
    place();
}

void TextInput::setText(const std::wstring& t) {
    ensureEdit();
    m_changing = true;
    SetWindowTextW(m_edit, t.c_str());
    m_changing = false;
    a11y.description = t;
    invalidate();
}
std::wstring TextInput::text() const {
    if (!m_edit) return L"";
    int n = GetWindowTextLengthW(m_edit);
    std::wstring s((size_t)n + 1, L'\0');
    GetWindowTextW(m_edit, s.data(), n + 1);
    s.resize((size_t)n);
    return s;
}
void TextInput::focusField() {
    ensureEdit();
    if (m_edit) {
        SetFocus(m_edit);
        SendMessageW(m_edit, EM_SETSEL, 0, -1);
    }
}

void TextInput::paint(Painter& p) {
    if (m_edit && shown() != m_lastShown) place();  // something moved over / away from the field
    const Palette& pal = Pal();
    if (m_edit && (m_focusA.moving() || m_hover.moving()))
        InvalidateRect(m_edit, nullptr, FALSE);  // its background follows the field's colour
    Rect r = localBounds();
    float f = m_focusA.value(), hv = m_hover.value();
    p.fillRound(r, r.h / 2, Mix(pal.high, pal.highest, std::max(hv * 0.6f, f)));
    p.strokeRound(r, r.h / 2, 1 + f, Mix(WithAlpha(pal.outlineVar, 0.9f), pal.primary, f));
    // the magnifier from the system icon font
    if (searchIcon) {
        TextStyle s;
        s.family = L"Segoe Fluent Icons";
        s.size = 14;
        s.trim = false;
        if (!H()->text().hasSystemFont(L"Segoe Fluent Icons")) s.family = L"Segoe MDL2 Assets";
        auto l = p.text().layout(L"\xE721", s, 24, 24);
        p.drawText(l.Get(), Point{14, r.h / 2 - 9}, pal.textDim);
    }
    if (!m_focused && (!m_edit || GetWindowTextLengthW(m_edit) == 0)) {
        TextStyle s;
        s.size = 14.5f;
        auto l = p.text().layout(m_placeholder, s, r.w - 60);
        DWRITE_TEXT_METRICS tm{};
        l->GetMetrics(&tm);
        p.drawText(l.Get(), Point{searchIcon ? 44.0f : 16.0f, (r.h - tm.height) / 2}, pal.textDim);
    }
}

bool TextInput::pointer(const PointerEvent& e) {
    if (e.type == PointerEvent::Down && e.button == 1) {
        H()->setFocus(this);
        return true;
    }
    return false;
}
void TextInput::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(IDC_IBEAM);
    invalidate();
}

void TextInput::focusChanged(bool f) {
    m_focused = f;
    m_focusA.animateTo(f ? 1.0f : 0.0f, 140);
    place();
    if (f && m_edit && GetFocus() != m_edit) SetFocus(m_edit);
    invalidate();
}

LRESULT TextInput::controlColors(HDC dc) {
    const Palette& pal = Pal();
    Color bgc = Mix(pal.high, pal.highest, std::max(m_hover.value() * 0.6f, m_focusA.value()));
    auto to8 = [](float v) { return (uint32_t)std::lround(std::clamp(v, 0.0f, 1.0f) * 255); };
    uint32_t rgb = to8(bgc.r) | (to8(bgc.g) << 8) | (to8(bgc.b) << 16);
    if (rgb != m_brushRgb) {
        if (m_brush) DeleteObject(m_brush);
        m_brush = CreateSolidBrush(rgb);
        m_brushRgb = rgb;
    }
    SetTextColor(dc, to8(pal.text.r) | (to8(pal.text.g) << 8) | (to8(pal.text.b) << 16));
    SetBkColor(dc, rgb);
    return (LRESULT)m_brush;
}

void TextInput::notification(WORD code) {
    if (code == EN_CHANGE && !m_changing) {
        a11y.description = text();
        place();
        invalidate();
        if (onChange) onChange(text());
    } else if (code == EN_SETFOCUS) {
        if (H()->focus() != this) {
            H()->setFocus(this);
        }
        invalidate();
    } else if (code == EN_KILLFOCUS) {
        if (m_focused) {
            m_focused = false;
            m_focusA.animateTo(0, 140);
            place();
            invalidate();
        }
        if (H()->focus() == this) H()->setFocus(nullptr);
    }
}

}  // namespace cr
