// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Controller bindings: which physical button triggers which command. The D-pad and left stick are
// not listed; they always move focus. Every command owns one button and every button serves one
// command, so a rebind swaps the two.

#include <array>
#include <cstddef>
#include <cstdint>

namespace vw {
enum class PadCommand : uint8_t {
  Accept,
  Back,
  ContextMenu,
  PlayPause,
  PauseAnywhere,
  Previous,
  Next,
  VolumeDown,
  VolumeUp,
  Mute,
  NowPlaying,
  LetterJump,
  Count
};
enum class PadButton : uint8_t { A, B, X, Y, LB, RB, LT, RT, Start, Select, L3, R3, Count };
inline constexpr size_t kPadCommands = static_cast<size_t>(PadCommand::Count);
inline constexpr size_t kPadButtons = static_cast<size_t>(PadButton::Count);

// One button index per command (indexed by PadCommand).
using PadBindings = std::array<uint8_t, kPadCommands>;

PadBindings DefaultPadBindings();
// Gives `command` the `button`; the command that held it receives the displaced button.
void RebindPad(PadBindings& bindings, PadCommand command, PadButton button);
// Repairs duplicate or out-of-range entries (a damaged settings file) with the defaults.
bool PadBindingsValid(const PadBindings& bindings);
const char* PadCommandId(size_t command);
const wchar_t* PadCommandName(size_t command);
const char* PadButtonId(size_t button);
const wchar_t* PadButtonName(size_t button);
}  // namespace vw
