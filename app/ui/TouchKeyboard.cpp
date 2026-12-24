// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TouchKeyboard.h"

#include "util/Log.h"

#include <dwmapi.h>
#include <inputpaneinterop.h>
#include <roapi.h>
#include <shellapi.h>
#include <shobjidl_core.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <wrl/client.h>

namespace cr {
namespace {
// The Windows touch keyboard service. A desktop app that draws its own controls is not seen as
// an editable field by the automatic "show when tapping a text box" behaviour, so the keyboard
// is asked for directly, the way the system's own on-screen keyboard button does it.
MIDL_INTERFACE("37c994e7-432b-4834-a2f7-dce1f13b834b") ITipInvocation : public IUnknown {
  virtual HRESULT STDMETHODCALLTYPE Toggle(HWND window) = 0;

  ITipInvocation(const ITipInvocation&) = delete;
  ITipInvocation& operator=(const ITipInvocation&) = delete;
  ITipInvocation(ITipInvocation&&) = delete;
  ITipInvocation& operator=(ITipInvocation&&) = delete;

 protected:
  // released through IUnknown, never deleted; a virtual destructor would shift the COM vtable
  ~ITipInvocation() = default;
};
constexpr CLSID kUiHostNoLaunch = {.Data1 = 0x4ce576fa,
                                   .Data2 = 0x83dc,
                                   .Data3 = 0x4f88,
                                   .Data4 = {0x95, 0x1c, 0x9d, 0x07, 0x82, 0xb4, 0xe3, 0x76}};

// The documented way to ask where the keyboard is. It only knows a docked one, so the keyboard's
// own window is looked at as well.
bool KeyboardDocked() {
  Microsoft::WRL::ComPtr<IFrameworkInputPane> pane;
  RECT area{};
  return SUCCEEDED(CoCreateInstance(CLSID_FrameworkInputPane, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&pane))) &&
         SUCCEEDED(pane->Location(&area)) && (IsRectEmpty(&area) == 0);
}

bool KeyboardWindowShowing() {
  auto* const keyboard = FindWindowW(L"IPTip_Main_Window", nullptr);
  if (keyboard == nullptr || (IsWindowVisible(keyboard) == 0)) return false;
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
    auto const factory = winrt::get_activation_factory<InputPane, IInputPaneInterop>();
    InputPane pane{nullptr};
    winrt::check_hresult(
        factory->GetForWindow(owner, winrt::guid_of<InputPane>(), winrt::put_abi(pane)));
    pane.TryShow();
  } catch (winrt::hresult_error const& error) {
    // Keyboard availability must never prevent editing with a hardware keyboard/IME.
    vw::Log("touch keyboard unavailable: {:08x}", static_cast<uint32_t>(error.code().value));
  }
  RoUninitialize();
}
}  // namespace

void RequestTouchKeyboard(HWND owner) {
  // The service below only toggles, so it must never be asked while the keyboard is up.
  bool const docked = KeyboardDocked(), window = KeyboardWindowShowing();
  RECT frame{};
  GetWindowRect(owner, &frame);
  vw::Log("touch keyboard: tap, docked {}, keyboard window {}, app at {},{} to {},{}", docked,
          window, frame.left, frame.top, frame.right, frame.bottom);
  if (docked || window) return;
  if (ToggleKeyboardService()) return;
  // The service was not running: start the keyboard program, then ask the other way as well.
  ShellExecuteW(nullptr, L"open", L"TabTip.exe", nullptr, nullptr, SW_HIDE);
  ShowWithInputPane(owner);
}
}  // namespace cr
