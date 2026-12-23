// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/PadBindings.h"

#include "util/I18n.h"

#include <algorithm>

namespace vw {
namespace {
constexpr size_t Index(PadCommand command) {
  return static_cast<size_t>(command);
}
constexpr uint8_t Index(PadButton button) {
  return static_cast<uint8_t>(button);
}
}  // namespace

PadBindings DefaultPadBindings() {
  PadBindings result{};
  result[Index(PadCommand::Accept)] = Index(PadButton::A);
  result[Index(PadCommand::Back)] = Index(PadButton::B);
  result[Index(PadCommand::ContextMenu)] = Index(PadButton::Y);
  result[Index(PadCommand::PlayPause)] = Index(PadButton::X);
  result[Index(PadCommand::PauseAnywhere)] = Index(PadButton::Select);
  result[Index(PadCommand::Previous)] = Index(PadButton::LB);
  result[Index(PadCommand::Next)] = Index(PadButton::RB);
  result[Index(PadCommand::VolumeDown)] = Index(PadButton::LT);
  result[Index(PadCommand::VolumeUp)] = Index(PadButton::RT);
  result[Index(PadCommand::Mute)] = Index(PadButton::R3);
  result[Index(PadCommand::NowPlaying)] = Index(PadButton::Start);
  result[Index(PadCommand::LetterJump)] = Index(PadButton::L3);
  return result;
}

void RebindPad(PadBindings& bindings, PadCommand command, PadButton button) {
  uint8_t const wanted = Index(button);
  uint8_t& mine = bindings[Index(command)];
  uint8_t const previous = mine;
  std::ranges::replace_if(
      bindings, [&](uint8_t const& other) { return &other != &mine && other == wanted; }, previous);
  mine = wanted;
}

bool PadBindingsValid(const PadBindings& bindings) {
  std::array<bool, kPadButtons> used{};
  for (uint8_t const button : bindings) {
    if (button >= kPadButtons || used[button]) return false;
    used[button] = true;
  }
  return true;
}

const char* PadCommandId(size_t command) {
  static constexpr const char* ids[] = {"accept",   "back",     "context",    "playPause",
                                        "pause",    "previous", "next",       "volumeDown",
                                        "volumeUp", "mute",     "nowPlaying", "letterJump"};
  return command < kPadCommands ? ids[command] : "";
}

const wchar_t* PadCommandName(size_t command) {
  static constexpr const wchar_t* names[] = {
      TrNoop(L"Select / Activate"), TrNoop(L"Back / Cancel"),    TrNoop(L"Context Menu"),
      TrNoop(L"Play / Pause"),      TrNoop(L"Pause (Anywhere)"), TrNoop(L"Previous Track"),
      TrNoop(L"Next Track"),        TrNoop(L"Volume Down"),      TrNoop(L"Volume Up"),
      TrNoop(L"Mute / Unmute"),     TrNoop(L"Open Now Playing"), TrNoop(L"Jump to Letter")};
  return command < kPadCommands ? TrP(names[command]) : L"";
}

const char* PadButtonId(size_t button) {
  static constexpr const char* ids[] = {"a",  "b",  "x",     "y",      "lb", "rb",
                                        "lt", "rt", "start", "select", "l3", "r3"};
  return button < kPadButtons ? ids[button] : "";
}

const wchar_t* PadButtonName(size_t button) {
  static constexpr const wchar_t* names[] = {L"A",  L"B",  L"X",     L"Y",      L"LB", L"RB",
                                             L"LT", L"RT", L"Start", L"Select", L"L3", L"R3"};
  return button < kPadButtons ? names[button] : L"";
}
}  // namespace vw
