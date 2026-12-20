// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TouchKeyboard.h"
#include <inputpaneinterop.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <roapi.h>

namespace cr {
void RequestTouchKeyboard(HWND owner) {
  HRESULT const initialized = RoInitialize(RO_INIT_SINGLETHREADED);
  if (FAILED(initialized)) return;
  try {
    using winrt::Windows::UI::ViewManagement::InputPane;
    auto factory = winrt::get_activation_factory<InputPane, IInputPaneInterop>();
    InputPane pane{nullptr};
    winrt::check_hresult(factory->GetForWindow(owner, winrt::guid_of<InputPane>(),
                                               winrt::put_abi(pane)));
    // Windows decides whether a hardware keyboard makes the SIP unnecessary.
    pane.TryShow();
  } catch (winrt::hresult_error const&) {
    // Keyboard availability must never prevent editing with a hardware keyboard/IME.
  }
  RoUninitialize();
}
}
