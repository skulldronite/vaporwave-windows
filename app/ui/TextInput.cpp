#include "ui/TextInput.h"

#include "util/Log.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>

#pragma comment(lib, "comctl32.lib")

namespace cr {

namespace {
// The window property that links the host window to its TextInput (SetPropW / GetPropW).
constexpr wchar_t kTextInputProp[] = L"Vaporwave.TextInput";
constexpr UINT_PTR kEditSubclassId = 1;

TextInput* FromHost(HWND host) {
    return static_cast<TextInput*>(GetPropW(host, kTextInputProp));
}
}  // namespace

LRESULT CALLBACK EditProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR /*id*/, DWORD_PTR /*refData*/) {
    if (m == WM_NCDESTROY) {  // the subclass must be removed before the edit box is gone
        RemoveWindowSubclass(h, EditProc, kEditSubclassId);
        return DefSubclassProc(h, m, w, l);
    }
    // The edit box is the only child of its host window, which carries the link to the TextInput.
    TextInput const* t = FromHost(GetParent(h));
    if (t == nullptr) return DefSubclassProc(h, m, w, l);
    if (m == WM_LBUTTONDOWN && t->onActivate) t->onActivate();
    if (m == WM_KEYDOWN) {
        if (w == 'F' && GetKeyState(VK_CONTROL) < 0 && t->onActivate) {
            SendMessageW(h, EM_SETSEL, 0, -1);
            t->onActivate();
            return 0;
        }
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
    if (m == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE || w == VK_TAB || (w == 6 && t->onActivate)))
        return 0;  // no beep
    return DefSubclassProc(h, m, w, l);
}

LRESULT CALLBACK EditHostProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCDESTROY) {  // a window must remove its properties before it is gone
        RemovePropW(h, kTextInputProp);
        return DefWindowProcW(h, m, w, l);
    }
    if (TextInput* t = FromHost(h); t != nullptr) {
        if (m == WM_CLOSE) {
            // Alt+F4 on the native edit must close the app, not destroy only this owned helper window.
            H()->sysCommand(SC_CLOSE);
            return 0;
        }
        if (m == WM_CTLCOLOREDIT) return t->controlColors(reinterpret_cast<HDC>(w));
        // A control's WM_COMMAND carries the sender's handle in lParam: compare it with the edit box's handle.
        if (m == WM_COMMAND && l == reinterpret_cast<LPARAM>(t->m_edit)) {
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
    if (m_host != nullptr) {
        if (H() != nullptr) H()->unregisterEdit(m_host);
        DestroyWindow(m_host);
    }  // takes the edit box with it
    if (m_font != nullptr) DeleteObject(m_font);
    if (m_brush != nullptr) DeleteObject(m_brush);
}

void TextInput::ensureEdit() {
    if ((m_edit != nullptr) || (H() == nullptr)) return;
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
    if (m_host == nullptr) {
        vw::Log("text input: cannot create the edit host window (error {})", GetLastError());
        return;
    }
    if (SetPropW(m_host, kTextInputProp, this) == FALSE) {
        vw::Log("text input: cannot link the edit host window (error {})", GetLastError());
        DestroyWindow(m_host);
        m_host = nullptr;
        return;
    }
    H()->registerEdit(m_host, this);
    m_edit =
        CreateWindowExW(0, L"EDIT", L"", DWORD{WS_CHILD} | DWORD{WS_VISIBLE} | DWORD{ES_AUTOHSCROLL} | DWORD{ES_LEFT},
                        0, 0, 10, 10, m_host, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (m_edit == nullptr) {
        vw::Log("text input: cannot create the edit box (error {})", GetLastError());
        return;
    }
    SetWindowSubclass(m_edit, EditProc, kEditSubclassId, 0);
    SendMessageW(m_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
}

bool TextInput::shown() const {
    for (const Widget* w = this; w != nullptr; w = w->parent())
        if (!w->visible) return false;
    // covered by something drawn above it (the full-screen player, a menu): the native box floats above everything,
    // so it must hide
    Point const c = toWindow(Point{.x = m_bounds.w / 2, .y = m_bounds.h / 2});
    Widget const* top = H()->topWidgetAt(c);
    for (const Widget* w = top; w != nullptr; w = w->parent())
        if (w == this) return true;
    return false;
}

void TextInput::place() {
    if (m_edit == nullptr) return;
    float const s = H()->scale();
    if (m_fontScale != s) {  // the font follows the monitor's scale
        if (m_font != nullptr) DeleteObject(m_font);
        m_font = CreateFontW(-static_cast<int>(std::lround(14.5f * s)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                             L"Segoe UI Variable Text");
        SendMessageW(m_edit, WM_SETFONT, reinterpret_cast<WPARAM>(m_font), TRUE);
        m_fontScale = s;
    }
    // an empty, unfocused field shows our own placeholder instead of the (opaque) native box
    bool const needBox = m_focused || GetWindowTextLengthW(m_edit) > 0;
    m_lastShown = shown();
    if (!m_lastShown || (IsIconic(H()->hwnd()) != 0) || !needBox) {
        ShowWindow(m_host, SW_HIDE);
        return;
    }
    float const inset = searchIcon ? 44.0f : 16.0f;
    Point const tl = toWindow(Point{.x = inset, .y = (m_bounds.h - 22) / 2});
    POINT pt{.x = static_cast<LONG>(std::lround(tl.x * s)), .y = static_cast<LONG>(std::lround(tl.y * s))};
    ClientToScreen(H()->hwnd(), &pt);
    const int w = static_cast<int>(std::lround(std::max(10.0f, m_bounds.w - inset - 14 - trailingInset) * s)),
              h = static_cast<int>(std::lround(22 * s));
    SetWindowPos(m_host, HWND_TOP, pt.x, pt.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

Size TextInput::measure(Size avail) {
    return Size{.w = avail.w, .h = 40};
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
    if (m_edit == nullptr) return L"";
    int const n = GetWindowTextLengthW(m_edit);
    std::wstring s(static_cast<size_t>(n) + 1, L'\0');
    GetWindowTextW(m_edit, s.data(), n + 1);
    s.resize(static_cast<size_t>(n));
    return s;
}
void TextInput::caretToEnd() {
    if (m_edit == nullptr) return;
    int const end = GetWindowTextLengthW(m_edit);
    SendMessageW(m_edit, EM_SETSEL, end, end);
}
void TextInput::focusField() {
    ensureEdit();
    if (m_edit != nullptr) {
        SetFocus(m_edit);
        SendMessageW(m_edit, EM_SETSEL, 0, -1);
    }
}

void TextInput::paint(Painter& p) {
    if ((m_edit != nullptr) && shown() != m_lastShown) place();  // something moved over / away from the field
    const Palette& pal = Pal();
    if ((m_edit != nullptr) && (m_focusA.moving() || m_hover.moving()))
        InvalidateRect(m_edit, nullptr, FALSE);  // its background follows the field's colour
    Rect const r = localBounds();
    const float f = m_focusA.value(), hv = m_hover.value();
    p.fillRound(r, r.h / 2, Mix(pal.high, pal.highest, std::max(hv * 0.6f, f)));
    p.strokeRound(r, r.h / 2, 1 + f, Mix(WithAlpha(pal.outlineVar, 0.9f), pal.primary, f));
    // the magnifier from the system icon font
    if (searchIcon) {
        TextStyle s;
        s.family = L"Segoe Fluent Icons";
        s.size = 14;
        s.trim = false;
        if (!H()->text().hasSystemFont(L"Segoe Fluent Icons")) s.family = L"Segoe MDL2 Assets";
        auto const l = p.text().layout(L"\xE721", s, 24, 24);
        p.drawText(l.Get(), Point{.x = 14, .y = r.h / 2 - 9}, pal.textDim);
    }
    if (!m_focused && ((m_edit == nullptr) || GetWindowTextLengthW(m_edit) == 0)) {
        TextStyle s;
        s.size = 14.5f;
        auto const l = p.text().layout(m_placeholder, s, r.w - 60);
        DWRITE_TEXT_METRICS tm{};
        l->GetMetrics(&tm);
        p.drawText(l.Get(), Point{.x = searchIcon ? 44.0f : 16.0f, .y = (r.h - tm.height) / 2}, pal.textDim);
    }
}

bool TextInput::pointer(const PointerEvent& e) {
    if (e.type == PointerEvent::Down && e.button == 1) {
        H()->setFocus(this);
        if (onActivate) onActivate();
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
    if (f && (m_edit != nullptr) && GetFocus() != m_edit) SetFocus(m_edit);
    invalidate();
}

LRESULT TextInput::controlColors(HDC dc) {
    const Palette& pal = Pal();
    Color const bgc = Mix(pal.high, pal.highest, std::max(m_hover.value() * 0.6f, m_focusA.value()));
    auto const to8 = [](float v) { return static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); };
    uint32_t const rgb = to8(bgc.r) | (to8(bgc.g) << 8u) | (to8(bgc.b) << 16u);
    if (rgb != m_brushRgb) {
        if (m_brush != nullptr) DeleteObject(m_brush);
        m_brush = CreateSolidBrush(rgb);
        m_brushRgb = rgb;
    }
    SetTextColor(dc, to8(pal.text.r) | (to8(pal.text.g) << 8u) | (to8(pal.text.b) << 16u));
    SetBkColor(dc, rgb);
    return reinterpret_cast<LRESULT>(m_brush);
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
