// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Settings: the Shortcuts card, every action with its keys drawn as keycaps.
#include "ui/KeyCap.h"
#include "ui/SettingsInternal.h"
#include "ui/ShortcutEditor.h"
#include "ui/TileGrid.h"

namespace cr::settings_detail {

namespace {

// "Ctrl + Right" -> the caps "Ctrl" and "Right"
std::vector<std::wstring> KeyParts(const vw::ShortcutBinding& binding) {
  std::vector<std::wstring> parts;
  std::wstring const name = vw::ShortcutKeyName(binding);
  size_t from = 0;
  while (true) {
    size_t const at = name.find(L" + ", from);
    if (at == std::wstring::npos) break;
    parts.push_back(name.substr(from, at - from));
    from = at + 3;
  }
  parts.push_back(name.substr(from));
  return parts;
}

std::shared_ptr<Widget> ShortcutTile(size_t action, const std::vector<vw::ShortcutBinding>& keys) {
  auto const tile = std::make_shared<Stack>(false);
  tile->spacing = 12;
  tile->cross = Align::Center;
  auto const caps = std::make_shared<Stack>(false);
  caps->spacing = 4;
  caps->cross = Align::Center;
  for (size_t slot = 0; slot < keys.size(); ++slot) {
    if (slot > 0) caps->add(DimLabel(L"/", 13, 400));
    auto const parts = KeyParts(keys[slot]);
    for (size_t part = 0; part < parts.size(); ++part) {
      if (part > 0) caps->add(DimLabel(L"+", 12, 400));
      caps->add(std::make_shared<KeyCap>(parts[part]));
    }
  }
  if (keys.empty()) caps->add(DimLabel(L"Unassigned", 12.5f, 400));
  auto const name = DimLabel(vw::ShortcutName(action), 13.5f, 500);
  name->flex = 1;
  tile->add(name);
  tile->add(caps);
  return tile;
}
}  // namespace

void SettingsPage::buildShortcuts() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 14;
  card->cross = Align::Stretch;
  auto const edit = std::make_shared<IconButton>(L"\xE70F", 16.0f, 30.0f,
      [] { ShowShortcutEditor(); }, false, L"Segoe Fluent Icons");
  edit->a11y.name = edit->tooltip = L"Customize Shortcuts";
  card->add(SectionHead(L"\xE765", L"Shortcuts", edit));
  m_shortcutGrid = std::make_shared<TileGrid>();
  m_shortcutGrid->minColumnWidth = 280;
  m_shortcutGrid->maxColumns = 2;
  card->add(m_shortcutGrid);
  fold->addSection(card, true);
  refreshShortcuts();
}

void SettingsPage::refreshShortcuts() {
  auto const& bindings = Ctl().user.settings.shortcuts;
  // this runs on every tick: the tiles are only rebuilt when a binding changed
  if (m_summaryBuilt && bindings == m_lastBindings) return;
  m_summaryBuilt = true;
  m_lastBindings = bindings;
  m_shortcutGrid->clearChildren();
  for (size_t action = 0; action < bindings.size(); ++action)
    m_shortcutGrid->add(ShortcutTile(action, bindings[action]));
  invalidateLayout();
}

}  // namespace cr::settings_detail
