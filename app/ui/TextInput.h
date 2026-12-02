#pragma once
// A text field. Typing, selection, copy / paste, undo, right-click menu and input methods (Japanese, Chinese, emoji
// panel...) all come from the native Windows edit control, which sits inside the field; the rest of the app only sees
// this widget (text, placeholder, change / submit events), so the native control can be replaced by a custom one later
// without touching any screen.
//
// The native control lives in a small borderless window owned by the main window and placed over the text area of the
// field: child windows are hidden by a flip-model swap chain, a separate top-level window is not.
#include "ui/Widget.h"

#include <functional>

namespace cr {

class TextInput : public Widget {
public:
    explicit TextInput(std::wstring placeholder = L"");
    ~TextInput() override;
    TextInput(const TextInput&) = delete;
    TextInput& operator=(const TextInput&) = delete;
    TextInput(TextInput&&) = delete;
    TextInput& operator=(TextInput&&) = delete;

    void setText(const std::wstring& t);
    std::wstring text() const;
    void setPlaceholder(std::wstring p) {
        m_placeholder = std::move(p);
        invalidate();
    }
    void caretToEnd();
    float trailingInset = 0;
    std::function<void()> onActivate;                   // deliberate pointer click, including the native edit
    void focusField();                                  // puts the caret in the field
    std::function<void(const std::wstring&)> onChange;  // every edit
    std::function<void(const std::wstring&)> onSubmit;  // Enter
    std::function<void()> onEscape;
    bool searchIcon = true;  // the magnifier on the left (the search box); off for plain name fields

    Size measure(Size avail) override;
    void arrange(Rect r) override;
    void paint(Painter& p) override;
    bool pointer(const PointerEvent& e) override;
    void hover(bool on) override;
    void focusChanged(bool f) override;

    void place();  // moves the native box to match the widget (after layout / the window moved)
    LRESULT controlColors(HDC dc);
    void notification(WORD code);

private:
    void ensureEdit();
    bool shown() const;
    HWND m_host = nullptr, m_edit = nullptr;
    HFONT m_font = nullptr;
    HBRUSH m_brush = nullptr;
    uint32_t m_brushRgb = 0xFFFFFFFF;
    std::wstring m_placeholder;
    AnimatedFloat m_focusA{0}, m_hover{0};
    bool m_focused = false, m_changing = false, m_lastShown = false;
    float m_fontScale = 0;
    friend LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    friend LRESULT CALLBACK EditHostProc(HWND, UINT, WPARAM, LPARAM);
};

}  // namespace cr
