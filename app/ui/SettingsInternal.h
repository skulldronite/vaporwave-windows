// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "core/App.h"
#include "core/FileAssoc.h"
#include "core/Pickers.h"
#include "ui/AppearanceTiles.h"
#include "ui/Panels.h"
#include "ui/PresetButton.h"
#include "ui/Reveal.h"
#include "ui/StorageCard.h"
#include "ui/TextInput.h"
#include "ui/TileGrid.h"
#include "util/Log.h"
#include "util/Text.h"

#include <shellapi.h>

#include <array>
#include <cmath>
#include <format>

namespace cr::settings_detail {
class SettingsPage : public ColumnPage {
 public:
  SettingsPage() : ColumnPage(L"Settings", L"Make Vaporwave look and sound the way you like", 820) {
    column->maxWidth = 1700;
    fold->singleMax = 820;
    fold->minTwoColumn = 1060;
    fold->balanceColumns = false;
    buildAppearance();
    buildLibrary();
    m_storage = MakeStorageCard();
    fold->addSection(m_storage, false, 1);
    buildDefaultPlayer();
    buildAbout();
    buildShortcuts();
    refreshFolders();
    highlight();
  }

  void shown() override {
    refreshFolders();
    highlight();
  }
  void arrange(Rect r) override {
    ColumnPage::arrange(r);
    if (m_followReveal) followReveal();
  }
  void tick() override {
    if ((Pal().dark ? 1 : 0) != m_editMode) {  // the theme changed (Windows, with System chosen)
      m_editMode = Pal().dark ? 1 : 0;
      loadEditedColour();
      highlight();
    }
    if (m_customReveal->update()) {
      invalidateLayout();
    } else {
      m_followReveal = false;
    }
    refreshShortcuts();
    TickStorageCard(*m_storage);
    const auto& f = Ctl().user.settings.folders;
    if (f != m_lastFolders)
      refreshFolders();
    else
      updateScanInfo();
  }

 private:
  void buildAppearance();

  void loadEditedColour();

  // the picker values -> swatch, hex field and (optionally) the saved colour of the mode being
  // edited
  void applyCustom(bool writeHex, bool store, bool markKind = true);

  void resetColour();

  void highlight();
  void showCustom(bool on);
  void followReveal();

  void buildLibrary();

  void refreshFolders();

  void updateScanInfo();

  void buildDefaultPlayer();

  void buildShortcuts();
  void refreshShortcuts();

  void buildAbout();

  std::array<std::shared_ptr<ThemeTile>, 3> m_themeTiles;
  std::array<std::shared_ptr<PresetButton>, 3> m_kindChips;
  std::shared_ptr<Stack> m_custom, m_folderList;
  std::shared_ptr<Label> m_scanInfo;
  std::shared_ptr<Panel> m_storage;
  std::shared_ptr<Reveal> m_customReveal;
  bool m_customShown = false, m_followReveal = false;
  std::shared_ptr<TileGrid> m_shortcutGrid;
  std::shared_ptr<ColorPicker> m_picker;
  std::shared_ptr<ColorDot> m_swatch;
  std::shared_ptr<TextInput> m_hex;
  std::vector<std::string> m_lastFolders;
  vw::ShortcutMap m_lastBindings;  // what the shortcut tiles show
  bool m_summaryBuilt = false;
  std::wstring m_lastScan;
  float m_h = 330, m_s = 0.65f, m_v = 0.85f;
  int m_editMode = 1;
  bool m_syncing = false;
};
}  // namespace cr::settings_detail
