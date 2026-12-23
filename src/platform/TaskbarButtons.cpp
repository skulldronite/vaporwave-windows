// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "platform/TaskbarButtons.h"

#include "util/I18n.h"
#include "util/Log.h"

#include <shobjidl.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace vw {

namespace {
constexpr UINT kIdPrev = 9001, kIdPlay = 9002, kIdNext = 9003;

// White glyph on a transparent background, rasterised with 4x4 supersampling into a premultiplied
// BGRA icon.
HICON MakeGlyphIcon(int size, const std::function<bool(float, float)>& inside) {
  BITMAPV5HEADER bi = {};
  bi.bV5Size = sizeof bi;
  bi.bV5Width = size;
  bi.bV5Height = -size;
  bi.bV5Planes = 1;
  bi.bV5BitCount = 32;
  bi.bV5Compression = BI_BITFIELDS;
  bi.bV5RedMask = 0x00FF0000;
  bi.bV5GreenMask = 0x0000FF00;
  bi.bV5BlueMask = 0x000000FF;
  bi.bV5AlphaMask = 0xFF000000;
  void* bits = nullptr;
  HDC dc = GetDC(nullptr);
  HBITMAP color =
      CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
  ReleaseDC(nullptr, dc);
  if ((color == nullptr) || (bits == nullptr)) return nullptr;
  auto* px = static_cast<uint32_t*>(bits);
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      int hit = 0;
      for (int sy = 0; sy < 4; ++sy)
        for (int sx = 0; sx < 4; ++sx)
          if (inside((static_cast<float>(x) + (static_cast<float>(sx) + 0.5f) / 4.0f) /
                         static_cast<float>(size),
                     (static_cast<float>(y) + (static_cast<float>(sy) + 0.5f) / 4.0f) /
                         static_cast<float>(size)))
            ++hit;
      auto const a = static_cast<uint32_t>(hit * 255 / 16);
      px[y * size + x] = (a << 24u) | (a << 16u) | (a << 8u) | a;  // premultiplied white
    }
  HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
  ICONINFO ii = {};
  ii.fIcon = TRUE;
  ii.hbmColor = color;
  ii.hbmMask = mask;
  HICON icon = CreateIconIndirect(&ii);
  DeleteObject(color);
  DeleteObject(mask);
  return icon;
}

bool InTriangle(float x, float y, float ax, float ay, float bx, float by, float cx, float cy) {
  auto const s = [](float px, float py, float x1, float y1, float x2, float y2) {
    return (px - x2) * (y1 - y2) - (x1 - x2) * (py - y2);
  };
  const float d1 = s(x, y, ax, ay, bx, by), d2 = s(x, y, bx, by, cx, cy),
              d3 = s(x, y, cx, cy, ax, ay);
  const bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
  return !(neg && pos);
}

}  // namespace

void TaskbarButtons::makeIcons() {
  int const size = std::max(16, GetSystemMetrics(SM_CXSMICON));
  m_play = MakeGlyphIcon(size, [](float x, float y) {
    return InTriangle(x, y, 0.28f, 0.16f, 0.28f, 0.84f, 0.84f, 0.5f);
  });
  m_pause = MakeGlyphIcon(size, [](float x, float y) {
    return y > 0.18f && y < 0.82f && ((x > 0.22f && x < 0.42f) || (x > 0.58f && x < 0.78f));
  });
  m_prev = MakeGlyphIcon(size, [](float x, float y) {
    return (x > 0.18f && x < 0.28f && y > 0.2f && y < 0.8f) ||
           InTriangle(x, y, 0.82f, 0.2f, 0.82f, 0.8f, 0.30f, 0.5f);
  });
  m_next = MakeGlyphIcon(size, [](float x, float y) {
    return (x > 0.72f && x < 0.82f && y > 0.2f && y < 0.8f) ||
           InTriangle(x, y, 0.18f, 0.2f, 0.18f, 0.8f, 0.70f, 0.5f);
  });
}

void TaskbarButtons::init(HWND hwnd) {
  m_hwnd = hwnd;
  if (m_added) return;
  if (FAILED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&m_list))) ||
      (m_list == nullptr))
    return;
  if (FAILED(m_list->HrInit())) {
    m_list->Release();
    m_list = nullptr;
    return;
  }
  makeIcons();
  THUMBBUTTON b[3] = {{.dwMask = THB_ICON | THB_TOOLTIP | THB_FLAGS,
                       .iId = kIdPrev,
                       .iBitmap = 0,
                       .hIcon = m_prev,
                       .szTip = {},
                       .dwFlags = THBF_ENABLED},
                      {.dwMask = THB_ICON | THB_TOOLTIP | THB_FLAGS,
                       .iId = kIdPlay,
                       .iBitmap = 0,
                       .hIcon = m_playing ? m_pause : m_play,
                       .szTip = {},
                       .dwFlags = THBF_ENABLED},
                      {.dwMask = THB_ICON | THB_TOOLTIP | THB_FLAGS,
                       .iId = kIdNext,
                       .iBitmap = 0,
                       .hIcon = m_next,
                       .szTip = {},
                       .dwFlags = THBF_ENABLED}};
  wcscpy_s(b[0].szTip, Tr(L"Previous").c_str());
  wcscpy_s(b[1].szTip, Tr(L"Play / Pause").c_str());
  wcscpy_s(b[2].szTip, Tr(L"Next").c_str());
  if (SUCCEEDED(m_list->ThumbBarAddButtons(hwnd, 3, b))) {
    m_added = true;
    Log("taskbar thumbnail buttons added");
  }
}

void TaskbarButtons::setPlaying(bool playing) {
  if (playing == m_playing) return;
  m_playing = playing;
  if (!m_added || (m_list == nullptr)) return;
  THUMBBUTTON b{.dwMask = THB_ICON | THB_TOOLTIP,
                .iId = kIdPlay,
                .iBitmap = 0,
                .hIcon = playing ? m_pause : m_play,
                .szTip = {},
                .dwFlags = THBF_ENABLED};
  wcscpy_s(b.szTip, Tr(playing ? L"Pause" : L"Play").c_str());
  m_list->ThumbBarUpdateButtons(m_hwnd, 1, &b);
}

namespace {
// An update that changes only a button's tooltip. Every member is named, because dwMask has no
// zero value to start from.
THUMBBUTTON TooltipButton(UINT id, const std::wstring& tip) {
  THUMBBUTTON button{.dwMask = THB_TOOLTIP,
                     .iId = id,
                     .iBitmap = 0,
                     .hIcon = nullptr,
                     .szTip = {},
                     .dwFlags = THBF_ENABLED};
  wcscpy_s(button.szTip, tip.c_str());
  return button;
}
}  // namespace

void TaskbarButtons::retranslate() {
  if (!m_added || (m_list == nullptr)) return;
  THUMBBUTTON b[3]{TooltipButton(kIdPrev, Tr(L"Previous")),
                   TooltipButton(kIdPlay, Tr(m_playing ? L"Pause" : L"Play")),
                   TooltipButton(kIdNext, Tr(L"Next"))};
  m_list->ThumbBarUpdateButtons(m_hwnd, 3, b);
}

MediaCommand TaskbarButtons::fromCommand(WPARAM wParam) {
  if (HIWORD(wParam) != THBN_CLICKED) return MediaCommand::None;
  switch (LOWORD(wParam)) {
    case kIdPrev:
      return MediaCommand::Prev;
    case kIdPlay:
      return MediaCommand::Toggle;
    case kIdNext:
      return MediaCommand::Next;
    default:
      return MediaCommand::None;
  }
}

TaskbarButtons::~TaskbarButtons() {
  if (m_list != nullptr) m_list->Release();
  for (HICON i : {m_prev, m_next, m_play, m_pause})
    if (i != nullptr) DestroyIcon(i);
}

}  // namespace vw
