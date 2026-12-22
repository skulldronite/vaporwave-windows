// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/WindowInternal.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/ControllerKeyboard.h"
#include "ui/WindowNavigation.h"
#include <xinput.h>
#include <cmath>
#include <limits>

namespace cr {
using window_detail::FirstScroll;
using window_detail::NearestScroll;
using window_detail::VisibleTarget;
using window_detail::Within;
using window_detail::WindowRect;

void Window::padAction(PadAction action) {
  m_kbFocus = m_controllerFocus = true;
  hideTip(); setHover(nullptr);
  if (m_focus) m_focus->focusChanged(true);
  if (action == PadAction::Left || action == PadAction::Right ||
      action == PadAction::Up || action == PadAction::Down) {
    UINT const vk = action == PadAction::Left ? VK_LEFT : action == PadAction::Right ? VK_RIGHT :
                    action == PadAction::Up ? VK_UP : VK_DOWN;
    auto* slider = dynamic_cast<Slider*>(m_focus);
    bool const alongSlider = slider && (slider->vertical ? (vk == VK_UP || vk == VK_DOWN)
                                                       : (vk == VK_LEFT || vk == VK_RIGHT));
    bool const editor = alongSlider || (m_focus && !slider && m_focus->directTouch()) ||
                        dynamic_cast<TextInput*>(m_focus);
    bool const menu = !m_popups.empty() && m_popups.back()->w->a11y.role == Role::Menu;
    // Move-mode grips consume Up/Down; ordinary buttons let spatial focus navigate.
    if (m_focus && (editor || menu || m_focus->a11y.name == L"Reorder queue item") &&
        m_focus->key(KeyEvent{.vk = vk})) return;
    focusDirection(vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : 0,
                   vk == VK_UP ? -1 : vk == VK_DOWN ? 1 : 0);
  } else if (action == PadAction::Accept) {
    if (!m_focus) focusDirection(0, 1);
    else if (auto* input = dynamic_cast<TextInput*>(m_focus); input && input->controllerKeyboard)
      ShowControllerKeyboard(std::static_pointer_cast<TextInput>(input->shared_from_this()),
                             m_popups.empty() ? nullptr : m_popups.back()->w);
    else if (!inputKey(KeyEvent{.vk = VK_RETURN}) && m_focus && m_focus->invokable())
      m_focus->invoke();
  } else if (action == PadAction::Back) {
    if (!inputKey(KeyEvent{.vk = VK_ESCAPE}) && onPadCommand) onPadCommand(action);
  } else if (action == PadAction::Context) {
    if (!inputKey(KeyEvent{.vk = VK_APPS}) && m_focus) {
      Rect const rect = WindowRect(m_focus);
      Point const at{(rect.x + rect.w / 2) * scale(), (rect.y + rect.h / 2) * scale()};
      pointerEvent(PointerEvent::Down, at, 2);
      pointerEvent(PointerEvent::Up, at, 2);
    }
  } else if (m_popups.empty() && onPadCommand) onPadCommand(action);
  else if (action == PadAction::PlayPause && !m_popups.empty())
    m_popups.back()->w->captureKey(KeyEvent{.vk = VK_SPACE});
  requestFrame();
}

void Window::pollController() {
  HWND const foreground = GetForegroundWindow();
  bool const active = !m_opt.hidden && foreground &&
                     GetAncestor(foreground, GA_ROOT) == m_hwnd && !IsIconic(m_hwnd);
  if (!active) { m_padReady = false; m_padRepeat.reset(); return; }
  using GetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
  static GetState get = [] {
    auto module = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return module ? reinterpret_cast<GetState>(GetProcAddress(module, "XInputGetState")) : nullptr;
  }();
  if (!get) return;
  double const now = NowMs();
  XINPUT_STATE state{};
  if (m_padIndex < 0) {
    if (now < m_padScanAt) return;
    m_padScanAt = now + 1000;
    for (DWORD index = 0; index < XUSER_MAX_COUNT; ++index)
      if (get(index, &state) == ERROR_SUCCESS) { m_padIndex = static_cast<int>(index); break; }
    if (m_padIndex < 0) return;
    m_padReady = false;
  } else if (get(static_cast<DWORD>(m_padIndex), &state) != ERROR_SUCCESS) {
    m_padIndex = -1; m_padReady = false; m_padRepeat.reset(); return;
  }
  unsigned buttons = state.Gamepad.wButtons;
  int const x = StickDirection(state.Gamepad.sThumbLX);
  int const y = StickDirection(state.Gamepad.sThumbLY);
  if (x < 0) buttons |= XINPUT_GAMEPAD_DPAD_LEFT;
  if (x > 0) buttons |= XINPUT_GAMEPAD_DPAD_RIGHT;
  if (y < 0) buttons |= XINPUT_GAMEPAD_DPAD_DOWN;
  if (y > 0) buttons |= XINPUT_GAMEPAD_DPAD_UP;
  if (!m_padReady) { m_padRepeat.reset(buttons); m_padReady = true; return; }
  unsigned const fired = m_padRepeat.update(buttons, 15, now);
  struct Binding { unsigned button; PadAction action; };
  static constexpr Binding bindings[] = {
    {XINPUT_GAMEPAD_DPAD_LEFT, PadAction::Left}, {XINPUT_GAMEPAD_DPAD_RIGHT, PadAction::Right},
    {XINPUT_GAMEPAD_DPAD_UP, PadAction::Up}, {XINPUT_GAMEPAD_DPAD_DOWN, PadAction::Down},
    {XINPUT_GAMEPAD_A, PadAction::Accept}, {XINPUT_GAMEPAD_B, PadAction::Back},
    {XINPUT_GAMEPAD_X, PadAction::PlayPause}, {XINPUT_GAMEPAD_Y, PadAction::Context},
    {XINPUT_GAMEPAD_LEFT_SHOULDER, PadAction::Previous},
    {XINPUT_GAMEPAD_RIGHT_SHOULDER, PadAction::Next}, {XINPUT_GAMEPAD_START, PadAction::Player}};
  for (auto const& binding : bindings) {
    if (!(fired & binding.button)) continue;
    padAction(binding.action);
    break;
  }
  int const scrollY = StickDirection(state.Gamepad.sThumbRY, 12000);
  if (scrollY) {
    Widget* root = m_popups.empty() ? m_root.get() : m_popups.back()->w.get();
    auto* scroll = NearestScroll(m_focus);
    if (!scroll || !Within(scroll, root)) scroll = FirstScroll(root);
    if (scroll) scroll->scrollTo(scroll->offset() - static_cast<float>(scrollY) * 18, true);
  }
}

void Window::drawControllerFocus(Painter& painter) {
  if (!m_controllerFocus || !m_focus || !VisibleTarget(m_focus)) return;
  if (!m_popups.empty() && !Within(m_focus, m_popups.back()->w.get())) return;
  painter.strokeRound(WindowRect(m_focus).inflated(2), 8, 1.5f, Pal().primary);
}
} // namespace cr
