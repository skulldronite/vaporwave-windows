// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/Shortcuts.h"

#include "util/I18n.h"

#include <windows.h>

#include <bit>

namespace vw {
bool ShortcutBinding::sameKey(const ShortcutBinding& other) const {
  return key == other.key && ctrl == other.ctrl && shift == other.shift && alt == other.alt;
}

ShortcutMap DefaultShortcuts() {
  ShortcutMap result;
  auto const add = [&](ShortcutAction action, uint32_t key, bool player = false) {
    result[static_cast<size_t>(action)].push_back(
        {.key = key, .ctrl = false, .shift = false, .alt = false, .playerOnly = player});
  };
  add(ShortcutAction::PlayPause, VK_SPACE);
  add(ShortcutAction::SeekBack, 'A');
  add(ShortcutAction::SeekBack, VK_LEFT, true);
  add(ShortcutAction::SeekForward, 'D');
  add(ShortcutAction::SeekForward, VK_RIGHT, true);
  add(ShortcutAction::VolumeUp, VK_UP, true);
  add(ShortcutAction::VolumeDown, VK_DOWN, true);
  add(ShortcutAction::Mute, 'M');
  add(ShortcutAction::OpenPlayer, VK_OEM_3);
  add(ShortcutAction::ClosePlayer, VK_ESCAPE, true);
  add(ShortcutAction::Shuffle, 'S');
  add(ShortcutAction::Normal, 'W');
  add(ShortcutAction::Slowed, 'Q');
  add(ShortcutAction::Nightcore, 'E');
  return result;
}

const char* ShortcutId(size_t action) {
  static constexpr const char* ids[] = {"playPause",  "seekBack", "seekForward", "volumeUp",
                                        "volumeDown", "mute",     "openPlayer",  "closePlayer",
                                        "shuffle",    "normal",   "slowed",      "nightcore"};
  return action < kShortcutActions ? ids[action] : "";
}
const wchar_t* ShortcutName(size_t action) {
  static constexpr const wchar_t* names[] = {
      TrNoop(L"Play / Pause"),     TrNoop(L"Seek Back"),
      TrNoop(L"Seek Forward"),     TrNoop(L"Volume Up"),
      TrNoop(L"Volume Down"),      TrNoop(L"Mute / Unmute"),
      TrNoop(L"Open Now Playing"), TrNoop(L"Close Now Playing"),
      TrNoop(L"Shuffle"),          TrNoop(L"Normal Speed"),
      TrNoop(L"Slowed"),           TrNoop(L"Nightcore")};
  return action < kShortcutActions ? TrP(names[action]) : L"";
}

bool AllowedShortcut(const ShortcutBinding& binding) {
  if (binding.key < VK_BACK || binding.key > VK_OEM_CLEAR) return false;
  if (binding.key == VK_SHIFT || binding.key == VK_CONTROL || binding.key == VK_MENU ||
      (binding.key >= VK_LWIN && binding.key <= VK_APPS) ||
      (binding.key >= VK_LSHIFT && binding.key <= VK_RMENU) ||
      (binding.key >= VK_BROWSER_BACK && binding.key <= VK_LAUNCH_APP2))
    return false;
  // Keep standard focus traversal, menu access and operating-system commands available.
  if (binding.key == VK_TAB || binding.key == VK_RETURN || binding.key == VK_F10 ||
      (binding.alt &&
       (binding.key == VK_F4 || binding.key == VK_SPACE || binding.key == VK_ESCAPE)) ||
      (binding.ctrl && (binding.key == VK_ESCAPE || (binding.alt && binding.key == VK_DELETE))))
    return false;
  return true;
}

std::wstring ShortcutKeyName(const ShortcutBinding& binding) {
  std::wstring result;
  if (binding.ctrl) result += L"Ctrl + ";
  if (binding.alt) result += L"Alt + ";
  if (binding.shift) result += L"Shift + ";
  UINT scan = MapVirtualKeyW(binding.key, MAPVK_VK_TO_VSC);
  if (binding.key == VK_LEFT || binding.key == VK_RIGHT || binding.key == VK_UP ||
      binding.key == VK_DOWN || binding.key == VK_HOME || binding.key == VK_END ||
      binding.key == VK_PRIOR || binding.key == VK_NEXT || binding.key == VK_INSERT ||
      binding.key == VK_DELETE || binding.key == VK_DIVIDE)
    scan |= 0x100U;
  wchar_t name[80]{};
  if (GetKeyNameTextW(std::bit_cast<LONG>(scan << 16U), name, 80) > 0)
    result += name;
  else
    result += Fmt(L"Key {}", binding.key);
  return result;
}
}  // namespace vw
