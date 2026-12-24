// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TextInput.h"

#include "ui/EditSelection.h"
#include "util/I18n.h"
#include "util/Log.h"

#include <algorithm>
#include <cmath>

namespace cr {
void TextInput::setEnabled(bool enabled) {
  a11y.enabled = enabled;
  if (m_edit != nullptr) EnableWindow(m_edit, enabled ? TRUE : FALSE);
  invalidate();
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

bool TextInput::shown() const {
  for (const Widget* w = this; w != nullptr; w = w->parent())
    if (!w->visible || !w->nativeContentVisible) return false;
  if (m_bounds.w <= 0 || m_bounds.h <= 0) return false;
  // covered by something drawn above it (the full-screen player, a menu): the native box floats
  // above everything, so it must hide
  Point const c = toWindow(Point{.x = m_bounds.w / 2, .y = m_bounds.h / 2});
  Widget const* top = H()->topWidgetAt(c);
  for (const Widget* w = top; w != nullptr; w = w->parent())
    if (w == this) return true;
  return false;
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
bool TextInput::character(wchar_t value) {
  if (!a11y.enabled) return false;
  ensureEdit();
  SendMessageW(m_edit, WM_CHAR, static_cast<WPARAM>(value), 0);
  return true;
}
bool TextInput::key(const KeyEvent& event) {
  if (event.vk != VK_LEFT && event.vk != VK_RIGHT && event.vk != VK_HOME && event.vk != VK_END &&
      event.vk != VK_BACK)
    return false;
  ensureEdit();
  if (event.vk == VK_LEFT || event.vk == VK_RIGHT) {
    // At the edge of the text there is nowhere left for the caret to go: let focus move on, so a
    // controller can never be trapped inside the field.
    auto const [first, last] = cr::EditSelection(m_edit);
    auto const length = static_cast<DWORD>(GetWindowTextLengthW(m_edit));
    if (event.vk == VK_LEFT && first == 0 && last == 0) return false;
    if (event.vk == VK_RIGHT && first >= length && last >= length) return false;
  }
  SendMessageW(m_edit, WM_KEYDOWN, event.vk, 0);
  if (event.vk == VK_BACK) character(L'\b');
  return true;
}
void TextInput::focusField() {
  ensureEdit();
  if (m_edit != nullptr) {
    H()->setFocus(this);
    SendMessageW(m_edit, EM_SETSEL, 0, -1);
  }
}

void TextInput::paint(Painter& p) {
  place();
  paintChrome(p);
  p.beginUnmirrored(m_inkBox);
  paintInk(p);
  p.endUnmirrored();
}

bool TextInput::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Down && e.button == 1) {
    H()->setFocus(this);
    place();
    float const scale = H()->scale();
    // the ink is drawn as left to right pixels, then mirrored with the window
    float const across =
        vw::CurrentLanguage().rtl ? m_inkBox.w - (e.pos.x - m_inkBox.x) : e.pos.x - m_inkBox.x;
    auto const x = static_cast<short>(std::lround(across * scale));
    auto const y = static_cast<short>(std::lround((e.pos.y - m_inkBox.y) * scale));
    double const now = NowMs();
    bool const twice = now - m_lastClick < GetDoubleClickTime() &&
                       std::abs(e.pos.x - m_clickAt.x) * scale <
                           static_cast<float>(GetSystemMetrics(SM_CXDOUBLECLK)) &&
                       std::abs(e.pos.y - m_clickAt.y) * scale <
                           static_cast<float>(GetSystemMetrics(SM_CYDOUBLECLK));
    m_lastClick = twice ? 0 : now;
    m_clickAt = e.pos;
    SendMessageW(m_edit, twice ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN,
                 e.shift ? MK_SHIFT | MK_LBUTTON : MK_LBUTTON, MAKELPARAM(x, y));
    // A real mouse releases over the edit box, which has captured it. A finger has no such
    // release, and an edit box that believes the button is still down ignores all typing.
    if (e.touch) SendMessageW(m_edit, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    return true;
  }
  if (e.type == PointerEvent::Down && e.button == 2) {
    H()->setFocus(this);
    POINT cursor{};
    GetCursorPos(&cursor);
    SendMessageW(m_edit, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(m_edit),
                 MAKELPARAM(cursor.x, cursor.y));
    invalidate();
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
  if (m_focused == f) return;
  m_focused = f;
  if (f) m_caretActivity = NowMs();
  m_focusA.animateTo(f ? 1.0f : 0.0f, searchStyle ? 320.0f : 140.0f);
  place();
  invalidate();
}

LRESULT TextInput::controlColors(HDC dc) {
  const Palette& pal = Pal();
  Color const bgc = Mix(pal.high, pal.highest, std::max(m_hover.value() * 0.6f, m_focusA.value()));
  auto const to8 = [](float v) {
    return static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255));
  };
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
    m_caretActivity = NowMs();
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
    Widget const* under = H()->topWidgetAt(CursorInWindow());
    auto const peer = focusPeer.lock();
    auto const* const foreground = GetForegroundWindow();
    if (foreground == H()->hwnd() || foreground == m_host) {
      for (auto const* widget = under; widget != nullptr; widget = widget->parent())
        if (widget == this || (peer && widget == peer.get())) return;
    }
    if (m_focused) {
      vw::Log("text input: focus left the field (window active {})", foreground == H()->hwnd());
      m_focused = false;
      m_focusA.animateTo(0, searchStyle ? 260.0f : 140.0f);
      place();
      invalidate();
    }
    if (H()->focus() == this) H()->setFocus(nullptr);
  }
}

}  // namespace cr
