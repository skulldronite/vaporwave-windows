#include "ui/TextInput.h"

#include "gfx/WindowTrace.h"
#include "util/Log.h"

#include <commctrl.h>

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
  if (m == WM_KEYDOWN || m == WM_CHAR || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP)
    t->m_caretActivity = NowMs();
  if ((m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) && t->onActivate) t->onActivate();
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
    POINT cursor{};
    GetCursorPos(&cursor);
    ScreenToClient(H()->hwnd(), &cursor);
    Point const point{static_cast<float>(cursor.x) / H()->scale(),
                      static_cast<float>(cursor.y) / H()->scale()};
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
  m_edit = CreateWindowExW(
      0, L"EDIT", L"", DWORD{WS_CHILD} | DWORD{WS_VISIBLE} | DWORD{ES_AUTOHSCROLL} | DWORD{ES_LEFT},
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
