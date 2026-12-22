// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TextInput.h"

#include "gfx/WindowTrace.h"
#include "ui/TouchKeyboard.h"
#include "util/I18n.h"
#include "util/Log.h"

#include <commctrl.h>
#include <algorithm>
#include <string_view>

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

LRESULT CALLBACK EditProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR /*id*/,
                          DWORD_PTR /*refData*/) {
  if (m == WM_NCDESTROY) {  // the subclass must be removed before the edit box is gone
    RemoveWindowSubclass(h, EditProc, kEditSubclassId);
    return DefSubclassProc(h, m, w, l);
  }
  // The edit box is the only child of its host window, which carries the link to the TextInput.
  TextInput* t = FromHost(GetParent(h));
  if (t == nullptr) return DefSubclassProc(h, m, w, l);
  if (t->inputKind != TextInput::InputKind::Text) {
    auto allowed = [t](std::wstring_view value) {
      if (t->inputKind == TextInput::InputKind::Number)
        return value.size() <= 4 && std::ranges::all_of(value, [](wchar_t c) {
          return c >= L'0' && c <= L'9';
        });
      if (value.size() > 10) return false;
      for (size_t i = 0; i < value.size(); ++i) {
        if (i == 4 || i == 7) { if (value[i] != L'-') return false; }
        else if (value[i] < L'0' || value[i] > L'9') return false;
      }
      return true;
    };
    auto accepts = [&](std::wstring_view inserted) {
      DWORD first = 0, last = 0;
      SendMessageW(h, EM_GETSEL, reinterpret_cast<WPARAM>(&first),
                   reinterpret_cast<LPARAM>(&last));
      auto value = t->text();
      value.replace(first, last - first, inserted);
      return allowed(value);
    };
    if (m == WM_CHAR && w >= 32 && w != 127) {
      auto value = t->text();
      DWORD first = 0, last = 0;
      SendMessageW(h, EM_GETSEL, reinterpret_cast<WPARAM>(&first),
                   reinterpret_cast<LPARAM>(&last));
      if (t->inputKind == TextInput::InputKind::Date && first == last &&
          first == value.size() && (first == 4 || first == 7) && w >= '0' && w <= '9') {
        wchar_t addition[] = {L'-', static_cast<wchar_t>(w), 0};
        if (accepts(addition)) SendMessageW(h, EM_REPLACESEL, TRUE,
                                          reinterpret_cast<LPARAM>(addition));
        return 0;
      }
      wchar_t const addition = static_cast<wchar_t>(w);
      if (!accepts(std::wstring_view(&addition, 1))) return 0;
    }
    if (m == EM_REPLACESEL && l && !t->m_changing &&
        !accepts(reinterpret_cast<const wchar_t*>(l))) return 0;
    if (m == WM_PASTE) {
      if (!OpenClipboard(h)) return 0;
      HANDLE const data = GetClipboardData(CF_UNICODETEXT);
      auto const* text = data ? static_cast<const wchar_t*>(GlobalLock(data)) : nullptr;
      if (!text) { CloseClipboard(); return 0; }
      std::wstring pasted = text;
      if (text) GlobalUnlock(data);
      CloseClipboard();
      if (!accepts(pasted)) return 0;
      SendMessageW(h, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(pasted.c_str()));
      return 0;
    }
  }
  if (m == WM_KEYDOWN || m == WM_CHAR || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP)
    t->m_caretActivity = NowMs();
  if ((m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) && t->onActivate) t->onActivate();
  if (m == WM_POINTERDOWN) {  // a finger on the edit box itself: bring up the touch keyboard
    POINTER_INPUT_TYPE type = PT_POINTER;
    if (GetPointerType(GET_POINTERID_WPARAM(w), &type) && type == PT_TOUCH)
      RequestTouchKeyboard(GetAncestor(h, GA_ROOT));
  }
  if (m == WM_KEYDOWN) {
    if (w == VK_BACK && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) {
      DWORD start = 0, end = 0;
      SendMessageW(h, EM_GETSEL, reinterpret_cast<WPARAM>(&start),
                   reinterpret_cast<LPARAM>(&end));
      if (start == end && start > 0) {
        // Let EDIT's own Ctrl+Left choose the word boundary, including Unicode and
        // punctuation. Delete that range as one undoable native edit.
        DefSubclassProc(h, WM_KEYDOWN, VK_LEFT, l);
        DWORD previous = 0;
        SendMessageW(h, EM_GETSEL, reinterpret_cast<WPARAM>(&previous), 0);
        SendMessageW(h, EM_SETSEL, previous, end);
      }
      SendMessageW(h, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
      Widget::invalidate();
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
    // a single-line edit box does not select all by itself
    if (w == 'A' && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) {
      SendMessageW(h, EM_SETSEL, 0, -1);
      Widget::invalidate();
      return 0;
    }
  }
  constexpr WPARAM kCtrlA = 1;  // the character Ctrl+A would type
  constexpr WPARAM kCtrlBackspace = 0x7F;  // EDIT otherwise inserts a DEL character
  if (m == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE || w == VK_TAB || w == kCtrlA ||
                       w == kCtrlBackspace))
    return 0;  // no beep
  if (m == WM_IME_STARTCOMPOSITION) {
    t->m_composing = true;
    t->m_inkTransition.set(1);
  }
  LRESULT const result = DefSubclassProc(h, m, w, l);
  // EDIT may hide the mouse pointer while typing. Our composited field restores it
  // immediately, rather than waiting for the next rendered frame to do so.
  if (m == WM_CHAR) {
    Point const point = CursorInWindow();
    for (auto* under = H()->topWidgetAt(point); under; under = under->parent()) {
      if (under == t) {
        H()->setCursor(IDC_IBEAM);
        SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
        break;
      }
    }
  }
  if (m == WM_IME_ENDCOMPOSITION) {
    t->m_composing = false;
    t->m_paintedText = t->text();
    t->m_inkTransition.set(1);
  }
  if (m == WM_KEYDOWN || m == WM_CHAR || m == WM_PASTE || m == WM_CUT || m == WM_UNDO ||
      m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_LBUTTONUP ||
      m == WM_IME_COMPOSITION)
    Widget::invalidate();
  return result;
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
    if (m == WM_CTLCOLORSTATIC) return t->controlColors(reinterpret_cast<HDC>(w));
    if (m == WM_TIMER) {
      if (t->m_focused) Widget::invalidate();
      return 0;
    }
    // A control's WM_COMMAND carries the sender's handle in lParam: compare it with the edit box's
    // handle.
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
  // Keep input out of DWM's top-level animation group. The empty child region also avoids a
  // layered child surface competing with the main DirectComposition surface during maximize.
  // WM_PRINTCLIENT still supplies the glyphs, selection and native editing behaviour.
  bool const legacy = window_trace::LegacyEditHost();
  DWORD const extended = legacy ? WS_EX_LAYERED | WS_EX_TOOLWINDOW : 0;
  m_host = CreateWindowExW(extended, L"VaporwaveEditHost", L"", legacy ? WS_POPUP : WS_CHILD,
                           0, 0, 10, 10,
                           H()->hwnd(), nullptr, GetModuleHandleW(nullptr), nullptr);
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
  // Native input stays active; only the main frame presents its text and selection pixels.
  if (legacy) {
    SetLayeredWindowAttributes(m_host, 0, 0, LWA_ALPHA);
  } else {
    HRGN const region = CreateRectRgn(0, 0, 0, 0);
    if (SetWindowRgn(m_host, region, FALSE) == 0) DeleteObject(region);
  }
  bool const rightToLeft = vw::CurrentLanguage().rtl && !centered;  // text starts at the right
  m_edit = CreateWindowExW(
      rightToLeft ? DWORD{WS_EX_RTLREADING} : DWORD{0}, L"EDIT", L"",
      DWORD{WS_CHILD} | DWORD{WS_VISIBLE} | DWORD{ES_AUTOHSCROLL} |
          (centered ? DWORD{ES_CENTER} : rightToLeft ? DWORD{ES_RIGHT} : DWORD{ES_LEFT}),
      0, 0, 10, 10, m_host, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (m_edit == nullptr) {
    vw::Log("text input: cannot create the edit box (error {})", GetLastError());
    return;
  }
  SetWindowSubclass(m_edit, EditProc, kEditSubclassId, 0);
  EnableWindow(m_edit, a11y.enabled ? TRUE : FALSE);
  SendMessageW(m_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
}

}  // namespace cr
