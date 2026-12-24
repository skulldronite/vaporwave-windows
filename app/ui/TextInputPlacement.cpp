// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/WindowTrace.h"
#include "ui/EditSelection.h"
#include "ui/TextInput.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cr {

void TextInput::place(bool afterPresent) {
  (void)afterPresent;
  if (m_edit == nullptr) return;
  float const scale = H()->scale();
  if (m_fontScale != scale) {
    if (m_font != nullptr) DeleteObject(m_font);
    m_font = CreateFontW(-static_cast<int>(std::lround(14.5f * scale)), 0, 0, 0, FW_NORMAL, FALSE,
                         FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    SendMessageW(m_edit, WM_SETFONT, reinterpret_cast<WPARAM>(m_font), TRUE);
    m_fontScale = scale;
  }
  auto* const dc = GetDC(m_edit);
  auto* const old = SelectObject(dc, m_font);
  TEXTMETRICW metrics{};
  GetTextMetricsW(dc, &metrics);
  SelectObject(dc, old);
  ReleaseDC(m_edit, dc);
  float const textHeight = static_cast<float>(metrics.tmHeight) / scale;
  float inset = 16.0f;
  if (searchIcon) inset = searchStyle ? 36.0f : 44.0f;
  m_inkBox = Rect{.x = inset,
                  .y = (m_bounds.h - textHeight) / 2,
                  .w = std::max(1.0f, m_bounds.w - inset - (centered ? inset : 14) - trailingInset),
                  .h = textHeight};
  Point const top = toWindow({.x = m_inkBox.x, .y = m_inkBox.y});
  int const boxWidth = std::max(1, static_cast<int>(std::lround(m_inkBox.w * scale)));
  POINT pixel{.x = static_cast<LONG>(std::lround(top.x * scale)),
              .y = static_cast<LONG>(std::lround(top.y * scale))};
  if (vw::CurrentLanguage().rtl) {  // the window is drawn mirrored
    RECT client{};
    GetClientRect(H()->hwnd(), &client);
    pixel.x = client.right - pixel.x - boxWidth;
  }
  bool const legacy = window_trace::LegacyEditHost();
  if (legacy) ClientToScreen(H()->hwnd(), &pixel);
  RECT current{};
  GetWindowRect(m_host, &current);
  POINT currentTop{.x = current.left, .y = current.top};
  if (!legacy) ScreenToClient(H()->hwnd(), &currentTop);
  if (currentTop.x != pixel.x || currentTop.y != pixel.y ||
      current.right - current.left != boxWidth || current.bottom - current.top != metrics.tmHeight)
    SetWindowPos(m_host, nullptr, pixel.x, pixel.y, boxWidth, metrics.tmHeight,
                 SWP_NOACTIVATE | SWP_NOZORDER);
  // EDIT must remain visible to rasterize through WM_PRINTCLIENT, even when unfocused.
  // The host has no visible region; only its composited snapshot reaches the screen.
  bool const want = shown() && (IsIconic(H()->hwnd()) == 0) && (IsWindowVisible(H()->hwnd()) != 0);
  if (want != (IsWindowVisible(m_host) != FALSE))
    ShowWindow(m_host, want ? SW_SHOWNOACTIVATE : SW_HIDE);
  if (want && (m_focused || keepCaret))
    SetTimer(m_host, 1, 250, nullptr);  // redraws the blinking caret
  else
    KillTimer(m_host, 1);
  if (want && m_focused) {
    auto const* const foreground = GetForegroundWindow();
    if (GetFocus() != m_edit && (foreground == H()->hwnd() || foreground == m_host))
      SetFocus(m_edit);
  } else if (!m_focused && GetFocus() == m_edit) {
    SetFocus(H()->hwnd());
  }
}

int TextInput::nativeCaretX() {
  POINT caret{};
  GetCaretPos(&caret);
  return static_cast<int>(caret.x);
}

// Without the keyboard focus the edit box has no caret, so its place is measured from the text.
int TextInput::measuredCaretX(DWORD at) const {
  std::wstring const current = text();
  if (current.empty())
    return vw::CurrentLanguage().rtl ? static_cast<int>(std::lround(m_inkBox.w * H()->scale())) - 1
                                     : 0;
  auto* const dc = GetDC(m_edit);
  auto* const old = SelectObject(dc, m_font);
  SIZE before{};
  GetTextExtentPoint32W(dc, current.c_str(), static_cast<int>(std::min<size_t>(at, current.size())),
                        &before);
  SelectObject(dc, old);
  ReleaseDC(m_edit, dc);
  auto const first = SendMessageW(m_edit, EM_POSFROMCHAR, 0, 0);
  return static_cast<short>(LOWORD(first)) + static_cast<int>(before.cx);
}

// The same native glyphs for focused and resting text, inside the page's clip and transform.
// No opaque HWND pixels or grey background can lag behind a scrolling frame.
void TextInput::paintInk(Painter& p) {
  if ((m_edit == nullptr) || m_inkBox.w <= 0 || m_inkBox.h <= 0) return;
  float const scale = H()->scale();
  float deletionCaret = -1;
  int const widthPx = std::max(1, static_cast<int>(std::lround(m_inkBox.w * scale)));
  int const heightPx = std::max(1, static_cast<int>(std::lround(m_inkBox.h * scale)));
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = widthPx;
  info.bmiHeader.biHeight = -heightPx;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  auto* const dc = CreateCompatibleDC(nullptr);
  auto* const dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  if ((dc == nullptr) || (dib == nullptr) || (bits == nullptr)) {
    if (dib != nullptr) DeleteObject(dib);
    if (dc != nullptr) DeleteDC(dc);
    return;
  }
  auto* const old = SelectObject(dc, dib);
  RECT box{.left = 0, .top = 0, .right = widthPx, .bottom = heightPx};
  auto* const brush = reinterpret_cast<HBRUSH>(controlColors(dc));
  FillRect(dc, &box, brush);
  if (!m_focused && text().empty()) {
    auto* const font = SelectObject(dc, m_font);
    auto const c = Pal().textDim;
    SetTextColor(dc, RGB(static_cast<BYTE>(c.r * 255), static_cast<BYTE>(c.g * 255),
                         static_cast<BYTE>(c.b * 255)));
    SetBkMode(dc, TRANSPARENT);
    UINT format = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
    if (vw::CurrentLanguage().rtl && !centered) format |= DT_RIGHT | DT_RTLREADING;
    DrawTextW(dc, m_placeholder.c_str(), -1, &box, format);
    SelectObject(dc, font);
  } else {
    SendMessageW(m_edit, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT);
  }
  GdiFlush();
  auto* pixels = static_cast<uint32_t*>(bits);
  for (int i = 0; i < widthPx * heightPx; ++i)
    pixels[i] |= 0xFF000000u;
  ComPtr<ID2D1Bitmap1> bitmap;
  auto const props = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_NONE,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  if (SUCCEEDED(
          p.dc()->CreateBitmap(D2D1::SizeU(static_cast<UINT>(widthPx), static_cast<UINT>(heightPx)),
                               bits, static_cast<UINT>(widthPx * 4), props, &bitmap))) {
    std::wstring const current = text();
    auto const [selectedStart, selectedEnd] = cr::EditSelection(m_edit);
    bool const sameSize = std::cmp_equal(m_inkWidth, widthPx) &&
                          std::cmp_equal(m_inkHeight, heightPx) &&
                          m_inkGeneration == H()->gfx().generation();
    // Glyphs wipe in only when a character or two was typed or deleted at the end. Anything else
    // (replacement, word deletion, paste, a new size) keeps glyphs and insertion point together.
    bool const restart = !sameSize || !searchStyle || m_composing || selectedStart != selectedEnd;
    bool const grew = current.size() > m_paintedText.size() &&
                      current.size() - m_paintedText.size() <= 2 &&
                      current.starts_with(m_paintedText);
    bool const shrank = m_paintedText.size() > current.size() &&
                        m_paintedText.size() - current.size() <= 2 &&
                        m_paintedText.starts_with(current);
    bool const wipe =
        !restart && (m_lastInk != nullptr) && current != m_paintedText && (grew || shrank);
    if (restart || (!wipe && current != m_paintedText)) {
      m_oldInk.Reset();
      m_inkTransition.set(1);
    } else if (wipe) {
      size_t prefix = 0;
      while (prefix < current.size() && prefix < m_paintedText.size() &&
             current[prefix] == m_paintedText[prefix])
        ++prefix;
      // Keep a UTF-16 surrogate pair together.
      if ((prefix != 0u) && prefix < current.size() && current[prefix] >= 0xDC00 &&
          current[prefix] <= 0xDFFF)
        --prefix;
      auto* const font = SelectObject(dc, m_font);
      SIZE extent{};
      GetTextExtentPoint32W(dc, current.c_str(), static_cast<int>(prefix), &extent);
      SelectObject(dc, font);
      LRESULT const position = SendMessageW(m_edit, EM_POSFROMCHAR, 0, 0);
      float const origin = static_cast<float>(static_cast<short>(LOWORD(position))) / scale;
      m_changeX = std::clamp(origin + static_cast<float>(extent.cx) / scale - 1, 0.0f, m_inkBox.w);
      auto* const editFont = SelectObject(dc, m_font);
      SIZE before{}, after{};
      GetTextExtentPoint32W(dc, m_paintedText.c_str(), static_cast<int>(m_paintedText.size()),
                            &before);
      GetTextExtentPoint32W(dc, current.c_str(), static_cast<int>(current.size()), &after);
      SelectObject(dc, editFont);
      m_changeEnd =
          std::clamp(origin + static_cast<float>(std::max(before.cx, after.cx)) / scale + 2,
                     m_changeX, m_inkBox.w);
      m_deleting = current.size() < m_paintedText.size();
      m_oldBlank = m_paintedText.empty();
      m_oldInk = m_lastInk;
      // A local glyph wipe, not a delayed text layout. Native caret/input stay immediate.
      // Limit it to a character so fast input never queues a long tail behind the caret.
      m_inkTransition.set(0.20f);
      m_inkTransition.animateTo(1, 120, EaseLinear);
    }
    float const progress = m_inkTransition.value();
    if ((m_oldInk != nullptr) && progress < 1) {
      Rect const changed{.x = m_inkBox.x + m_changeX,
                         .y = m_inkBox.y,
                         .w = m_inkBox.w - m_changeX,
                         .h = m_inkBox.h};
      p.bitmap(bitmap.Get(), m_inkBox);
      p.pushClip(changed);
      Color const background =
          Mix(Pal().high, Pal().highest, std::max(m_hover.value() * 0.6f, m_focusA.value()));
      p.fillRect(changed, background);
      if (!m_oldBlank) p.bitmap(m_oldInk.Get(), m_inkBox);
      float const edge = m_deleting ? m_changeEnd - (m_changeEnd - m_changeX) * progress
                                    : m_changeX + (m_changeEnd - m_changeX) * progress;
      if (m_deleting) deletionCaret = std::max(0.0f, edge - 2);
      Rect const reveal{.x = m_inkBox.x + (m_deleting ? edge : m_changeX),
                        .y = m_inkBox.y,
                        .w = m_deleting ? m_inkBox.w - edge : edge - m_changeX,
                        .h = m_inkBox.h};
      p.pushClip(reveal);
      p.bitmap(bitmap.Get(), m_inkBox);
      p.popClip();
      p.popClip();
      invalidate();
    } else {
      p.bitmap(bitmap.Get(), m_inkBox);
      m_oldInk.Reset();
    }
    m_lastInk = std::move(bitmap);
    m_paintedText = current;
    m_inkWidth = static_cast<UINT>(widthPx);
    m_inkHeight = static_cast<UINT>(heightPx);
    m_inkGeneration = H()->gfx().generation();
  }
  SelectObject(dc, old);
  DeleteObject(dib);
  DeleteDC(dc);
  auto const [start, end] = cr::EditSelection(m_edit);
  UINT const blink = GetCaretBlinkTime();
  bool const native = m_focused && GetFocus() == m_edit;
  if ((native || keepCaret) && start == end) {
    float const nativeX =
        static_cast<float>(native ? nativeCaretX() : measuredCaretX(start)) / scale;
    float const x = deletionCaret >= 0 ? std::max(nativeX, deletionCaret) : nativeX;
    // No independent caret easing: rapid edits must never accumulate a trailing gap.
    double const idle = std::max(0.0, NowMs() - m_caretActivity);
    if (blink == INFINITE || blink == 0 || static_cast<uint64_t>(idle) / blink % 2 == 0) {
      p.pushClip(m_inkBox);
      p.fillRect({.x = m_inkBox.x + x, .y = m_inkBox.y, .w = 1 / scale, .h = m_inkBox.h},
                 Pal().text);
      p.popClip();
    }
  }
}
}  // namespace cr
