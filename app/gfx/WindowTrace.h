// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "util/Log.h"

#include <windows.h>

#include <chrono>

namespace cr::window_trace {
inline bool Enabled() {
  static bool const enabled = [] {
    wchar_t value[8]{};
    return GetEnvironmentVariableW(L"VW_WINDOW_TRACE", value, 8) != 0 && value[0] == L'1';
  }();
  return enabled;
}
// Comparison only: the former transparent top-level edit host participates in HWND animations.
inline bool LegacyEditHost() {
  static bool const legacy = [] {
    wchar_t value[8]{};
    return Enabled() && GetEnvironmentVariableW(L"VW_WINDOW_LEGACY_EDIT_HOST", value, 8) != 0 &&
           value[0] == L'1';
  }();
  return legacy;
}
inline double Time() {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
// Tracing stays on until this time, set by the last interesting message.
inline double& TraceUntil() {
  static thread_local double value = 0;
  return value;
}
inline bool Active() {
  return Enabled() && Time() < TraceUntil();
}
class Step {
 public:
  Step(const Step&) = delete;
  Step& operator=(const Step&) = delete;
  Step(Step&&) = delete;
  Step& operator=(Step&&) = delete;
  explicit Step(const char* label) : name(label), start(Active() ? Time() : 0) {
    if (start != 0) vw::Log("window-trace {:.3f}: {} enter", start, name);
  }
  ~Step() {
    if (start != 0)
      vw::Log("window-trace {:.3f}: {} exit ({:.3f} ms)", Time(), name, Time() - start);
  }

 private:
  const char* name;
  double start;
};
class Message {
 public:
  Message(const Message&) = delete;
  Message& operator=(const Message&) = delete;
  Message(Message&&) = delete;
  Message& operator=(Message&&) = delete;
  Message(HWND window, UINT id, WPARAM param) : hwnd(window), message(id) {
    if (!Enabled()) return;
    if (message == WM_NCLBUTTONDOWN || message == WM_SYSCOMMAND) TraceUntil() = Time() + 1500;
    switch (message) {
      case WM_NCLBUTTONDOWN:
      case WM_NCLBUTTONUP:
      case WM_SYSCOMMAND:
      case WM_WINDOWPOSCHANGING:
      case WM_WINDOWPOSCHANGED:
      case WM_NCCALCSIZE:
      case WM_SIZE:
      case WM_NCPAINT:
      case WM_NCACTIVATE:
      case WM_SHOWWINDOW:
      case WM_ERASEBKGND:
      case WM_PAINT:
      case WM_ACTIVATE:
        if (Active()) {
          start = Time();
          vw::Log("window-trace {:.3f}: msg {:04X} param {:X} enter", start, message,
                  static_cast<unsigned long long>(param));
        }
        break;
      default:
        break;
    }
  }
  ~Message() {
    if (start == 0) return;
    RECT r{}, c{};
    GetWindowRect(hwnd, &r);
    GetClientRect(hwnd, &c);
    vw::Log(
        "window-trace {:.3f}: msg {:04X} exit ({:.3f} ms) rect {},{},{},{} "
        "client {}x{} visible {} iconic {} zoomed {}",
        Time(), message, Time() - start, r.left, r.top, r.right, r.bottom, c.right, c.bottom,
        IsWindowVisible(hwnd), IsIconic(hwnd), IsZoomed(hwnd));
  }

 private:
  HWND hwnd;
  UINT message;
  double start = 0;
};
}  // namespace cr::window_trace
