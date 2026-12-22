// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/Shortcuts.h"
#include "util/I18n.h"

#include <windows.h>

namespace vw {
bool ShortcutBinding::sameKey(const ShortcutBinding& other) const {
  return key == other.key && ctrl == other.ctrl && shift == other.shift && alt == other.alt;
}

ShortcutMap DefaultShortcuts() {
  ShortcutMap result;
  auto add = [&](ShortcutAction action, uint32_t key, bool player = false) {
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

bool AllowedShortcut(const ShortcutBinding& b) {
  if (b.key < VK_BACK || b.key > VK_OEM_CLEAR) return false;
  if (b.key == VK_SHIFT || b.key == VK_CONTROL || b.key == VK_MENU ||
      (b.key >= VK_LWIN && b.key <= VK_APPS) || (b.key >= VK_LSHIFT && b.key <= VK_RMENU) ||
      (b.key >= VK_BROWSER_BACK && b.key <= VK_LAUNCH_APP2))
    return false;
  // Keep standard focus traversal, menu access and operating-system commands available.
  if (b.key == VK_TAB || b.key == VK_RETURN || b.key == VK_F10 ||
      (b.alt && (b.key == VK_F4 || b.key == VK_SPACE || b.key == VK_ESCAPE)) ||
      (b.ctrl && (b.key == VK_ESCAPE || (b.alt && b.key == VK_DELETE))))
    return false;
  return true;
}

std::wstring ShortcutKeyName(const ShortcutBinding& b) {
  std::wstring result;
  if (b.ctrl) result += L"Ctrl + ";
  if (b.alt) result += L"Alt + ";
  if (b.shift) result += L"Shift + ";
  UINT scan = MapVirtualKeyW(b.key, MAPVK_VK_TO_VSC);
  if (b.key == VK_LEFT || b.key == VK_RIGHT || b.key == VK_UP || b.key == VK_DOWN ||
      b.key == VK_HOME || b.key == VK_END || b.key == VK_PRIOR || b.key == VK_NEXT ||
      b.key == VK_INSERT || b.key == VK_DELETE || b.key == VK_DIVIDE)
    scan |= 0x100;
  wchar_t name[80]{};
  if (GetKeyNameTextW(static_cast<LONG>(scan << 16), name, 80) > 0)
    result += name;
  else
    result += Fmt(L"Key {}", b.key);
  return result;
}

std::wstring ShortcutDescription(const std::vector<ShortcutBinding>& bindings) {
  std::wstring result;
  for (const auto& b : bindings) {
    if (!result.empty()) result += L" / ";
    result += ShortcutKeyName(b);
    if (b.playerOnly) result += L" (" + Tr(L"player") + L")";
  }
  return result.empty() ? Tr(L"Unassigned") : result;
}
}  // namespace vw
