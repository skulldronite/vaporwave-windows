// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The screen-reader bridge (Windows UI Automation). Every widget that carries an accessibility role
// is exposed as an automation element with its name, type, state and position; buttons can be
// invoked, switches toggled, sliders set, text fields read and written. Narrator, other screen
// readers and tools such as Accessibility Insights see the app through this.
#include "ui/Widget.h"

#include <vector>

namespace cr {

// what the bridge needs to know about the window
struct UiaHost {
  UiaHost() = default;
  UiaHost(const UiaHost&) = delete;
  UiaHost& operator=(const UiaHost&) = delete;
  UiaHost(UiaHost&&) = delete;
  UiaHost& operator=(UiaHost&&) = delete;
  virtual ~UiaHost() = default;
  [[nodiscard]] virtual HWND uiaHwnd() const = 0;
  [[nodiscard]] virtual Widget* uiaRoot() const = 0;
  [[nodiscard]] virtual std::vector<Widget*> uiaPopups() const = 0;  // topmost last
  [[nodiscard]] virtual float uiaScale() const = 0;
  [[nodiscard]] virtual Widget* uiaFocus() const = 0;
};

void UiaInit(UiaHost* host);
// WM_GETOBJECT: returns the result to give back, or 0 when the request is not for UI Automation
LRESULT UiaHandleGetObject(HWND hwnd, WPARAM w, LPARAM l);
void UiaFocusChanged(Widget* w);  // keyboard focus moved to w
void UiaStructureChanged();       // pages / popups came or went
void UiaShutdown();

}  // namespace cr
