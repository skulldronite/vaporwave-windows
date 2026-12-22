// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TouchKeyboard.h"
#include <dwmapi.h>
#include <inputpaneinterop.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <roapi.h>

namespace cr {
namespace {
// The Windows touch keyboard service. A desktop app that draws its own controls is not seen as
// an editable field by the automatic "show when tapping a text box" behaviour, so the keyboard
// is asked for directly, the way the system's own on-screen keyboard button does it.
MIDL_INTERFACE("37c994e7-432b-4834-a2f7-dce1f13b834b") ITipInvocation : public IUnknown {
  virtual HRESULT STDMETHODCALLTYPE Toggle(HWND window) = 0;
};
constexpr CLSID kUiHostNoLaunch = {
    0x4ce576fa, 0x83dc, 0x4f88, {0x95, 0x1c, 0x9d, 0x07, 0x82, 0xb4, 0xe3, 0x76}};

bool KeyboardShowing() {
  HWND const keyboard = FindWindowW(L"IPTip_Main_Window", nullptr);
  if (keyboard == nullptr || !IsWindowVisible(keyboard)) return false;
  BOOL cloaked = FALSE;
  DwmGetWindowAttribute(keyboard, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
  return cloaked == FALSE;
}

bool ToggleKeyboardService() {
  Microsoft::WRL::ComPtr<ITipInvocation> tip;
  if (FAILED(CoCreateInstance(kUiHostNoLaunch, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&tip))))
    return false;
  return SUCCEEDED(tip->Toggle(GetDesktopWindow()));
}

void ShowWithInputPane(HWND owner) {
  HRESULT const initialized = RoInitialize(RO_INIT_SINGLETHREADED);
  if (FAILED(initialized)) return;
  try {
    using winrt::Windows::UI::ViewManagement::InputPane;
    auto factory = winrt::get_activation_factory<InputPane, IInputPaneInterop>();
    InputPane pane{nullptr};
    winrt::check_hresult(factory->GetForWindow(owner, winrt::guid_of<InputPane>(),
                                               winrt::put_abi(pane)));
    pane.TryShow();
  } catch (winrt::hresult_error const&) {
    // Keyboard availability must never prevent editing with a hardware keyboard/IME.
  }
  RoUninitialize();
}
}  // namespace

void RequestTouchKeyboard(HWND owner) {
  if (KeyboardShowing()) return;
  if (ToggleKeyboardService()) return;
  // The service was not running: start the keyboard program, then ask the other way as well.
  ShellExecuteW(nullptr, L"open", L"TabTip.exe", nullptr, nullptr, SW_HIDE);
  ShowWithInputPane(owner);
}
}  // namespace cr
