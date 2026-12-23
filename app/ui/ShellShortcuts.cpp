// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/FirstFound.h"
#include "ui/ShellInternal.h"
#include "ui/TempoModes.h"

#include <algorithm>

namespace cr {
namespace {
bool IsInside(Widget const* widget, Widget const* area) {
  if (area == nullptr) return false;
  for (; widget != nullptr; widget = widget->parent())
    if (widget == area) return true;
  return false;
}

ScrollView* FindScroll(Widget* widget) {
  if (widget == nullptr || !widget->visible || !widget->a11y.exposed) return nullptr;
  if (auto* scroll = dynamic_cast<ScrollView*>(widget)) return scroll;
  return cr::FirstFound(widget->children(),
                        [&](auto const& child) { return FindScroll(child.get()); });
}
}  // namespace

void Shell::controllerCommand(PadAction action) {
  switch (action) {
    case PadAction::PlayPause:
    case PadAction::PauseAnywhere:
      Ctl().togglePlay();
      break;
    case PadAction::Mute:
      Ctl().setMuted(!Ctl().muted());
      break;
    case PadAction::Previous:
      Ctl().prevTrack();
      break;
    case PadAction::Next:
      Ctl().nextTrack();
      break;
    case PadAction::Player:
      if (m_np->visible)
        m_np->close();
      else
        m_np->open();
      break;
    case PadAction::Back:
      if (m_np && m_np->visible)
        m_np->close();
      else
        back();
      break;
    default:
      break;
  }
}

bool Shell::key(const KeyEvent& e) {
  Widget const* focus = H()->focus();
  if (dynamic_cast<TextInput const*>(focus) != nullptr) return false;
  auto& controller = Ctl();
  bool const player = (m_np && m_np->visible) || IsInside(focus, m_bar.get());
  vw::ShortcutBinding const pressed{.key = e.vk, .ctrl = e.ctrl, .shift = e.shift, .alt = e.alt};
  auto const& bindings = controller.user.settings.shortcuts;
  for (size_t index = 0; index < bindings.size(); ++index) {
    bool const matched =
        std::any_of(bindings[index].begin(), bindings[index].end(),
                    [&](const auto& b) { return b.sameKey(pressed) && (!b.playerOnly || player); });
    if (!matched) continue;
    auto const action = static_cast<vw::ShortcutAction>(index);
    if (action == vw::ShortcutAction::SeekBack || action == vw::ShortcutAction::SeekForward) {
      double const step = e.repeat ? 2.0 : 5.0;
      controller.seekRelative(action == vw::ShortcutAction::SeekBack ? -step : step);
      return true;
    }
    if (action == vw::ShortcutAction::VolumeUp || action == vw::ShortcutAction::VolumeDown) {
      float const step = action == vw::ShortcutAction::VolumeUp ? 0.05f : -0.05f;
      controller.setVolume(std::clamp(controller.audio.volume() + step, 0.0f, 1.0f));
      return true;
    }
    if (e.repeat) return true;
    switch (action) {
      case vw::ShortcutAction::PlayPause:
        controller.togglePlay();
        break;
      case vw::ShortcutAction::Mute:
        controller.setMuted(!controller.muted());
        break;
      case vw::ShortcutAction::OpenPlayer:
        m_np->open();
        break;
      case vw::ShortcutAction::ClosePlayer:
        if (!m_np || !m_np->visible) return false;
        m_np->close();
        break;
      case vw::ShortcutAction::Shuffle:
        controller.setShuffle(!controller.queue.shuffle());
        break;
      case vw::ShortcutAction::Normal:
        ApplyTempoPreset(-1);
        break;
      case vw::ShortcutAction::Slowed:
        ApplyTempoPreset(0);
        break;
      case vw::ShortcutAction::Nightcore:
        ApplyTempoPreset(3);
        break;
      default:
        return false;
    }
    return true;
  }
  if (!player && (e.vk == VK_UP || e.vk == VK_DOWN))
    if (auto* scroll = FindScroll(m_current)) return scroll->key(e);
  return false;
}

}  // namespace cr
