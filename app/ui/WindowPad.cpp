// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ControllerKeyboard.h"
#include "ui/Controls.h"
#include "ui/LetterJump.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/WindowInternal.h"
#include "ui/WindowNavigation.h"
#include "util/I18n.h"

#include <xinput.h>

#include <cmath>
#include <limits>

namespace cr {
using window_detail::FirstScroll;
using window_detail::LetterScroll;
using window_detail::NearestScroll;
using window_detail::VisibleTarget;
using window_detail::WindowRect;
using window_detail::Within;

namespace {
// The triggers are analog; they join the digital buttons as two extra bits above XInput's own.
constexpr unsigned kTriggerLeft = 0x10000, kTriggerRight = 0x20000;
constexpr unsigned kDirections = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN |
                                 XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
constexpr BYTE kTriggerThreshold = 40;
constexpr float kVolumePerTick = 0.014f;  // a full trigger pull: about 0 to 100 % in two seconds

unsigned ButtonMask(size_t button) {
  static constexpr unsigned masks[vw::kPadButtons] = {XINPUT_GAMEPAD_A,
                                                      XINPUT_GAMEPAD_B,
                                                      XINPUT_GAMEPAD_X,
                                                      XINPUT_GAMEPAD_Y,
                                                      XINPUT_GAMEPAD_LEFT_SHOULDER,
                                                      XINPUT_GAMEPAD_RIGHT_SHOULDER,
                                                      kTriggerLeft,
                                                      kTriggerRight,
                                                      XINPUT_GAMEPAD_START,
                                                      XINPUT_GAMEPAD_BACK,
                                                      XINPUT_GAMEPAD_LEFT_THUMB,
                                                      XINPUT_GAMEPAD_RIGHT_THUMB};
  return button < vw::kPadButtons ? masks[button] : 0;
}

PadAction ActionFor(vw::PadCommand command) {
  switch (command) {
    case vw::PadCommand::Accept:
      return PadAction::Accept;
    case vw::PadCommand::Back:
      return PadAction::Back;
    case vw::PadCommand::ContextMenu:
      return PadAction::Context;
    case vw::PadCommand::PlayPause:
      return PadAction::PlayPause;
    case vw::PadCommand::Previous:
      return PadAction::Previous;
    case vw::PadCommand::Next:
      return PadAction::Next;
    case vw::PadCommand::VolumeDown:
      return PadAction::VolumeDown;
    case vw::PadCommand::VolumeUp:
      return PadAction::VolumeUp;
    case vw::PadCommand::Mute:
      return PadAction::Mute;
    case vw::PadCommand::NowPlaying:
      return PadAction::Player;
    default:
      return PadAction::LetterJump;
  }
}

float TriggerAmount(BYTE value) {
  return std::clamp(static_cast<float>(value - kTriggerThreshold) / (255.0f - kTriggerThreshold),
                    0.2f, 1.0f);
}
}  // namespace

void Window::padDirection(PadAction action) {
  UINT vk = VK_DOWN;
  if (action == PadAction::Left)
    vk = VK_LEFT;
  else if (action == PadAction::Right)
    vk = VK_RIGHT;
  else if (action == PadAction::Up)
    vk = VK_UP;
  auto const* slider = dynamic_cast<Slider*>(m_focus);
  bool const alongSlider =
      (slider != nullptr) &&
      (slider->vertical ? (vk == VK_UP || vk == VK_DOWN) : (vk == VK_LEFT || vk == VK_RIGHT));
  bool const editor = alongSlider ||
                      ((m_focus != nullptr) && (slider == nullptr) && m_focus->directTouch()) ||
                      (dynamic_cast<TextInput*>(m_focus) != nullptr);
  bool const menu = !m_popups.empty() && m_popups.back()->w->a11y.role == Role::Menu;
  // Move-mode grips consume Up/Down and text fields consume Left/Right while the caret can still
  // move; everything else (including a caret at the end of its text) navigates spatially.
  if ((m_focus != nullptr) && (editor || menu || m_focus->a11y.name == Tr(L"Reorder queue item")) &&
      m_focus->key(KeyEvent{.vk = vk}))
    return;
  // one step left or right, up or down, for whichever arrow this is
  int const across = static_cast<int>(vk == VK_RIGHT) - static_cast<int>(vk == VK_LEFT);
  int const down = static_cast<int>(vk == VK_DOWN) - static_cast<int>(vk == VK_UP);
  focusDirection(across, down);
}

void Window::padAccept() {
  if (m_focus == nullptr) {
    focusDirection(0, 1);
    return;
  }
  if (auto* input = dynamic_cast<TextInput*>(m_focus)) {
    if (input->padActivate) {
      input->padActivate(m_popups.empty() ? nullptr : m_popups.back()->w);
      return;
    }
    if (input->controllerKeyboard) {
      ShowControllerKeyboard(std::static_pointer_cast<TextInput>(input->shared_from_this()),
                             m_popups.empty() ? nullptr : m_popups.back()->w);
      return;
    }
  }
  if (!inputKey(KeyEvent{.vk = VK_RETURN}) && (m_focus != nullptr) && m_focus->invokable())
    m_focus->invoke();
}

bool Window::padButton(vw::PadButton button) {
  if (m_popups.empty() || !m_popups.back()->w->padButton(button)) return false;
  m_kbFocus = m_controllerFocus = true;
  requestFrame();
  return true;
}

void Window::padAction(PadAction action) {
  m_kbFocus = m_controllerFocus = true;
  hideTip();
  setHover(nullptr);
  if (m_focus != nullptr) m_focus->focusChanged(true);
  switch (action) {
    case PadAction::Left:
    case PadAction::Right:
    case PadAction::Up:
    case PadAction::Down:
      padDirection(action);
      break;
    case PadAction::Accept:
      padAccept();
      break;
    case PadAction::Back:
      if (!inputKey(KeyEvent{.vk = VK_ESCAPE}) && onPadCommand) onPadCommand(action);
      break;
    case PadAction::Context:
      if (!inputKey(KeyEvent{.vk = VK_APPS}) && (m_focus != nullptr)) {
        Rect const rect = WindowRect(m_focus);
        Point const at{.x = (rect.x + rect.w / 2) * scale(), .y = (rect.y + rect.h / 2) * scale()};
        pointerEvent(PointerEvent::Down, at, 2);
        pointerEvent(PointerEvent::Up, at, 2);
      }
      break;
    case PadAction::Mute:
      if (onPadCommand) onPadCommand(action);  // useful behind a dialog too, unlike the others
      break;
    case PadAction::PlayPause:  // a dialog with its own playback takes it, else the music does
      if ((m_popups.empty() || !m_popups.back()->w->captureKey(KeyEvent{.vk = VK_SPACE})) &&
          onPadCommand)
        onPadCommand(action);
      break;
    case PadAction::LetterJump:
      if (m_popups.empty())
        if (auto* scroll = LetterScroll(m_focus, navRoot()))
          ShowLetterJump(std::static_pointer_cast<ScrollView>(scroll->shared_from_this()));
      break;
    default:
      if (m_popups.empty() && onPadCommand) onPadCommand(action);
      break;
  }
  requestFrame();
}

// The right stick scrolls the focused list; the harder it is pushed, the faster it moves.
void Window::padStickScroll(short value) {
  float const speed = StickScrollSpeed(value);
  if (speed <= 0) return;
  Widget* root = navRoot();
  auto* scroll = NearestScroll(m_focus);
  if ((scroll == nullptr) || !Within(scroll, root)) scroll = FirstScroll(root);
  if (scroll == nullptr) return;
  float const direction = value > 0 ? -1.0f : 1.0f;
  scroll->scrollTo(scroll->offset() + direction * speed * 120.0f, false);
}

void Window::pollController() {
  auto* const foreground = GetForegroundWindow();
  bool const active = !m_opt.hidden && (foreground != nullptr) &&
                      GetAncestor(foreground, GA_ROOT) == m_hwnd && (IsIconic(m_hwnd) == 0);
  if (!active) {
    m_padReady = false;
    m_padRepeat.reset();
    return;
  }
  using GetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
  static GetState get = [] {
    auto* module = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return module ? reinterpret_cast<GetState>(GetProcAddress(module, "XInputGetState")) : nullptr;
  }();
  if (get == nullptr) return;
  double const now = NowMs();
  XINPUT_STATE state{};
  if (m_padIndex < 0) {
    if (now < m_padScanAt) return;
    m_padScanAt = now + 1000;
    for (DWORD index = 0; index < XUSER_MAX_COUNT; ++index)
      if (get(index, &state) == ERROR_SUCCESS) {
        m_padIndex = static_cast<int>(index);
        break;
      }
    if (m_padIndex < 0) return;
    m_padReady = false;
  } else if (get(static_cast<DWORD>(m_padIndex), &state) != ERROR_SUCCESS) {
    m_padIndex = -1;
    m_padReady = false;
    m_padRepeat.reset();
    return;
  }
  unsigned buttons = state.Gamepad.wButtons;
  if (state.Gamepad.bLeftTrigger > kTriggerThreshold) buttons |= kTriggerLeft;
  if (state.Gamepad.bRightTrigger > kTriggerThreshold) buttons |= kTriggerRight;
  int const x = StickDirection(state.Gamepad.sThumbLX);
  int const y = StickDirection(state.Gamepad.sThumbLY);
  if (x < 0) buttons |= XINPUT_GAMEPAD_DPAD_LEFT;
  if (x > 0) buttons |= XINPUT_GAMEPAD_DPAD_RIGHT;
  if (y < 0) buttons |= XINPUT_GAMEPAD_DPAD_DOWN;
  if (y > 0) buttons |= XINPUT_GAMEPAD_DPAD_UP;
  if (!m_padReady) {
    m_padRepeat.reset(buttons);
    m_padReady = true;
    return;
  }
  unsigned repeating = kDirections;
  if (!m_popups.empty())
    for (size_t button = 0; button < vw::kPadButtons; ++button)
      if (m_popups.back()->w->padRepeats(static_cast<vw::PadButton>(button)))
        repeating |= ButtonMask(button);
  unsigned fired = m_padRepeat.update(buttons, repeating, now);
  if (m_padCapture) {  // the rebinding dialog is waiting for one button press
    for (size_t button = 0; button < vw::kPadButtons; ++button) {
      if ((fired & ButtonMask(button)) == 0u) continue;
      auto const done = std::move(m_padCapture);
      m_padCapture = nullptr;
      done(static_cast<vw::PadButton>(button));
      break;
    }
    return;
  }
  for (size_t button = 0; button < vw::kPadButtons; ++button) {
    unsigned const mask = ButtonMask(button);
    if ((fired & mask) == 0u || !padButton(static_cast<vw::PadButton>(button))) continue;
    fired &= ~mask;
    buttons &= ~mask;
  }
  struct Direction {
    unsigned button;
    PadAction action;
  };
  static constexpr Direction directions[] = {
      {.button = XINPUT_GAMEPAD_DPAD_LEFT, .action = PadAction::Left},
      {.button = XINPUT_GAMEPAD_DPAD_RIGHT, .action = PadAction::Right},
      {.button = XINPUT_GAMEPAD_DPAD_UP, .action = PadAction::Up},
      {.button = XINPUT_GAMEPAD_DPAD_DOWN, .action = PadAction::Down}};
  for (auto const& direction : directions) {
    if ((fired & direction.button) == 0u) continue;
    padAction(direction.action);
    break;
  }
  for (size_t command = 0; command < vw::kPadCommands; ++command) {
    unsigned const mask = ButtonMask(m_padBindings[command]);
    auto const which = static_cast<vw::PadCommand>(command);
    if (which == vw::PadCommand::VolumeUp || which == vw::PadCommand::VolumeDown) {
      if (((buttons & mask) == 0u) || !onPadVolume)
        continue;  // held: changes every tick, scaled by pull
      float amount = 1.0f;
      if (mask == kTriggerLeft) amount = TriggerAmount(state.Gamepad.bLeftTrigger);
      if (mask == kTriggerRight) amount = TriggerAmount(state.Gamepad.bRightTrigger);
      float const sign = which == vw::PadCommand::VolumeUp ? 1.0f : -1.0f;
      onPadVolume(sign * amount * kVolumePerTick);
    } else if ((fired & mask) != 0u) {
      padAction(ActionFor(which));
      break;
    }
  }
  padStickScroll(state.Gamepad.sThumbRY);
}

void Window::drawControllerFocus(Painter& painter) {
  if (!m_controllerFocus || (m_focus == nullptr) || !VisibleTarget(m_focus)) return;
  if (!Within(m_focus, navRoot())) return;
  painter.strokeRound(WindowRect(m_focus).inflated(2), 8, 1.5f, Pal().primary);
}
}  // namespace cr
