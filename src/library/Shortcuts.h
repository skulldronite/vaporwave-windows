// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vw {
enum class ShortcutAction : uint8_t {
  PlayPause,
  SeekBack,
  SeekForward,
  VolumeUp,
  VolumeDown,
  Mute,
  OpenPlayer,
  ClosePlayer,
  Shuffle,
  Normal,
  Slowed,
  Nightcore,
  Count
};
inline constexpr size_t kShortcutActions = static_cast<size_t>(ShortcutAction::Count);
struct ShortcutBinding {
  uint32_t key = 0;
  bool ctrl = false, shift = false, alt = false;
  bool playerOnly = false;
  bool sameKey(const ShortcutBinding& other) const;
  bool operator==(const ShortcutBinding&) const = default;
};
using ShortcutMap = std::array<std::vector<ShortcutBinding>, kShortcutActions>;
ShortcutMap DefaultShortcuts();
const char* ShortcutId(size_t action);
const wchar_t* ShortcutName(size_t action);
bool AllowedShortcut(const ShortcutBinding& binding);
std::wstring ShortcutKeyName(const ShortcutBinding& binding);
std::wstring ShortcutDescription(const std::vector<ShortcutBinding>& bindings);
}  // namespace vw
