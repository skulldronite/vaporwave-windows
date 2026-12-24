// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ShortcutEditor.h"

#include "core/App.h"
#include "library/Shortcuts.h"
#include "ui/KeyCap.h"
#include "ui/Panels.h"
#include "util/I18n.h"

#include <algorithm>
#include <utility>

namespace cr {
namespace {
using vw::ShortcutAction;

struct Group {
  const wchar_t* title = nullptr;
  std::vector<ShortcutAction> actions;
};
const std::vector<Group>& Groups() {
  static const std::vector<Group> groups = {
      {.title = TrNoop(L"Playback"),
       .actions = {ShortcutAction::PlayPause, ShortcutAction::Shuffle, ShortcutAction::Normal,
                   ShortcutAction::Slowed, ShortcutAction::Nightcore}},
      {.title = TrNoop(L"Seek"),
       .actions = {ShortcutAction::SeekBack, ShortcutAction::SeekForward}},
      {.title = TrNoop(L"Volume"),
       .actions = {ShortcutAction::VolumeUp, ShortcutAction::VolumeDown, ShortcutAction::Mute}},
      {.title = TrNoop(L"Player"),
       .actions = {ShortcutAction::OpenPlayer, ShortcutAction::ClosePlayer}}};
  return groups;
}

class ShortcutEditor : public Panel {
 public:
  ShortcutEditor() : Panel(true), m_draft(Ctl().user.settings.shortcuts) {
    padding = Insets(20);
    spacing = 12;
    cross = Align::Stretch;
    focusable = true;
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Customize Shortcuts");
    add(SectionHead(L"\xE765", a11y.name));
    add(DimLabel(
        Tr(L"Choose a key to replace it, or add an alternative. Escape cancels key capture. "
           L"Seek: 5 seconds per press, 2-second steps while held. Volume: 5% steps."),
        12.5f, 400));
    m_message = DimLabel(Tr(L"Text fields, menus, sliders and hardware media keys "
                            L"keep their controls."),
                         12.5f, 400);
    add(m_message);
    auto const scroll = std::make_shared<ScrollView>();
    scroll->flex = 1;
    m_rows = std::make_shared<Stack>(true);
    m_rows->spacing = 10;
    m_rows->cross = Align::Stretch;
    m_rows->padding = Insets(0, 0, 12, 0);  // keeps the keys clear of the scroll bar
    scroll->setContent(m_rows);
    add(scroll);
    m_conflict = std::make_shared<Button>(Tr(L"Use key and remove conflicting binding"), [this] {
      for (size_t action = 0; action < m_draft.size(); ++action) {
        auto& bindings = m_draft[action];
        for (size_t slot = bindings.size(); slot-- > 0;)
          if ((action != m_action || slot != m_slot) && bindings[slot].sameKey(m_pending))
            bindings.erase(bindings.begin() + static_cast<std::ptrdiff_t>(slot));
      }
      // The destination might have shifted when its own duplicate alternative was removed.
      auto& destination = m_draft[m_action];
      if (m_replace) {
        auto const found = std::ranges::find_if(
            destination, [this](const auto& b) { return b.sameKey(m_original); });
        if (found != destination.end()) *found = m_pending;
      } else {
        destination.push_back(m_pending);
      }
      finishCapture();
    });
    m_conflict->visible = false;
    add(m_conflict);
    auto const actions = std::make_shared<WrapRow>();
    actions->hGap = 8;
    actions->add(std::make_shared<Button>(Tr(L"Restore Defaults"), [this] {
      m_draft = vw::DefaultShortcuts();
      finishCapture();
    }));
    actions->add(std::make_shared<Button>(Tr(L"Cancel"), [] { H()->closePopups(); }));
    m_save = std::make_shared<Button>(
        Tr(L"Save"),
        [this] {
          Ctl().user.settings.shortcuts = m_draft;
          Ctl().user.markDirty();
          H()->closePopups();
          H()->showToast(Tr(L"Shortcuts saved"));
        },
        true);
    actions->add(m_save);
    add(actions);
    rebuild();
  }
  Size measure(Size avail) override {
    return {.w = std::min(820.0f, avail.w - 32), .h = std::min(700.0f, avail.h - 80)};
  }
  bool captureKey(const KeyEvent& e) override {
    if (!m_capturing) return false;
    if (m_conflict->visible && (e.vk == VK_TAB || ((e.vk == VK_RETURN || e.vk == VK_SPACE) &&
                                                   H()->focus() == m_conflict.get())))
      return false;
    if (e.repeat) return true;
    if (e.vk == VK_ESCAPE) {
      finishCapture();
      return true;
    }
    vw::ShortcutBinding binding{.key = e.vk,
                                .ctrl = e.ctrl,
                                .shift = e.shift,
                                .alt = e.alt,
                                .playerOnly = m_original.playerOnly};
    if (!vw::AllowedShortcut(binding) || GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) {
      m_message->setText(
          Tr(L"Choose another key. Modifier-only and reserved system keys "
             L"stay available."));
      return true;
    }
    if (e.vk == VK_LEFT || e.vk == VK_RIGHT || e.vk == VK_UP || e.vk == VK_DOWN)
      binding.playerOnly = true;
    m_pending = binding;
    for (size_t action = 0; action < m_draft.size(); ++action)
      for (size_t slot = 0; slot < m_draft[action].size(); ++slot)
        if ((action != m_action || slot != m_slot) && m_draft[action][slot].sameKey(binding)) {
          m_message->setText(Fmt(L"{} is assigned to {}. Replace it below, or choose another key.",
                                 vw::ShortcutKeyName(binding), vw::ShortcutName(action)));
          m_conflict->visible = true;
          invalidateLayout();
          return true;
        }
    if (m_replace)
      m_draft[m_action][m_slot] = binding;
    else
      m_draft[m_action].push_back(binding);
    finishCapture();
    return true;
  }

 private:
  void beginCapture(size_t action, size_t slot) {
    m_action = action;
    m_slot = slot;
    m_replace = slot < m_draft[action].size();
    m_original = m_replace ? m_draft[action][slot] : vw::ShortcutBinding{};
    if (!m_replace) {
      auto const type = static_cast<vw::ShortcutAction>(action);
      m_original.playerOnly = type == vw::ShortcutAction::VolumeUp ||
                              type == vw::ShortcutAction::VolumeDown ||
                              type == vw::ShortcutAction::ClosePlayer;
    }
    m_capturing = true;
    m_conflict->visible = false;
    m_message->setText(Fmt(L"Press a key for {}. Escape cancels.", vw::ShortcutName(action)));
    H()->setFocus(this);
    invalidateLayout();
  }
  void highlight(const std::shared_ptr<KeyCap>& cap) {  // the key about to be changed
    if (auto const before = m_marked.lock()) before->setSelected(false);
    m_marked = cap;
    if (cap) cap->setSelected(true);
  }
  void finishCapture() {
    highlight(nullptr);
    m_capturing = false;
    m_conflict->visible = false;
    m_message->setText(
        Tr(L"Changes take effect when you choose Save. Player-only bindings keep "
           L"their context; text fields and control navigation remain protected."));
    auto const self = std::static_pointer_cast<ShortcutEditor>(shared_from_this());
    H()->defer([self] {
      self->rebuild();
      H()->setFocus(self->m_save.get());
    });
    invalidateLayout();
  }
  void rebuild() {
    m_rows->clearChildren();
    m_rows->spacing = 6;
    for (const Group& group : Groups()) {
      auto const heading = DimLabel(TrP(group.title), 12.5f, 700);
      heading->margin = Insets(4, 8, 0, 0);
      m_rows->add(heading);
      auto const card = std::make_shared<Panel>(true, Panel::High, 12.0f);
      card->padding = Insets(16, 8);
      card->spacing = 4;
      card->cross = Align::Stretch;
      for (ShortcutAction const action : group.actions)
        card->add(actionRow(static_cast<size_t>(action)));
      m_rows->add(card);
    }
  }
  // "Play / pause      [Space (x)] [K (x)] [+ Add key]"
  std::shared_ptr<Widget> actionRow(size_t action) {
    auto const row = std::make_shared<Stack>(false);
    row->spacing = 12;
    row->cross = Align::Center;
    auto const name = std::make_shared<Label>(vw::ShortcutName(action), TextStyle{.weight = 600});
    name->width = 170;
    row->add(name);
    auto const caps = std::make_shared<WrapRow>();
    caps->flex = 1;
    caps->hGap = 6;
    caps->vGap = 2;
    bool contextual = false;
    for (size_t slot = 0; slot < m_draft[action].size(); ++slot) {
      auto const& binding = m_draft[action][slot];
      contextual = contextual || binding.playerOnly;
      auto const cap = std::make_shared<KeyCap>(vw::ShortcutKeyName(binding));
      cap->a11y.name = Fmt(L"{}: {}", vw::ShortcutName(action), cap->a11y.name);
      cap->activate(
          [this, action, slot, self = std::weak_ptr<KeyCap>(cap)] {
            beginCapture(action, slot);
            highlight(self.lock());
          },
          [this, action, slot] {
            auto& bindings = m_draft[action];
            bindings.erase(bindings.begin() + static_cast<std::ptrdiff_t>(slot));
            finishCapture();
          });
      cap->tooltip = Tr(L"Click to change this key");
      caps->add(cap);
    }
    if (m_draft[action].size() < 3) {
      auto const add = std::make_shared<KeyCap>(Tr(L"+ Add key"));
      add->dashed = true;
      add->reserveBadge = true;
      add->a11y.name = Fmt(L"Add a key for {}", vw::ShortcutName(action));
      add->activate([this, action, self = std::weak_ptr<KeyCap>(add)] {
        beginCapture(action, m_draft[action].size());
        highlight(self.lock());
      });
      caps->add(add);
    }
    row->add(caps);
    if (contextual) row->add(DimLabel(Tr(L"Player Only"), 12, 400));
    return row;
  }
  vw::ShortcutMap m_draft;
  vw::ShortcutBinding m_pending, m_original;
  std::shared_ptr<Stack> m_rows;
  std::shared_ptr<Label> m_message;
  std::shared_ptr<Button> m_conflict, m_save;
  std::weak_ptr<KeyCap> m_marked;
  size_t m_action = 0, m_slot = 0;
  bool m_capturing = false, m_replace = false;
};
}  // namespace

void ShowShortcutEditor() {
  H()->showPopup(std::make_shared<ShortcutEditor>(), Point{.x = -1, .y = -1}, true);
}
}  // namespace cr
