// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SettingsInternal.h"
#include "ui/TrackActions.h"

namespace cr::settings_detail {

void SettingsPage::buildDefaultPlayer() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 12;
  card->cross = Align::Stretch;
  card->add(SectionHead(L"\xE8D6", L"Default Player"));
  auto const defaults = std::make_shared<Stack>(false);
  defaults->spacing = 16; defaults->cross = Align::Center;
  auto const descriptionDefault = DimLabel(L"Choose Vaporwave for audio files in Windows.", 13, 400);
  descriptionDefault->style.trim = false; descriptionDefault->flex = 1;
  defaults->add(descriptionDefault);
  defaults->add(std::make_shared<Button>(L"Set Default", [] { OpenDefaultAppsSettings(); }, true));
  card->add(defaults);
  auto const openRow = std::make_shared<Stack>(false);
  openRow->spacing = 16;
  openRow->cross = Align::Center;
  auto const description = std::make_shared<Stack>(true);
  description->spacing = 3;
  description->cross = Align::Stretch;
  description->flex = 1;
  TextStyle settingTitle;
  settingTitle.size = 14;
  settingTitle.weight = 500;
  description->add(std::make_shared<Label>(L"Audio Files", settingTitle));
  description->add(DimLabel(L"Play files without adding a music folder.", 12.5f, 400));
  openRow->add(description);
  auto const open = std::make_shared<Button>(L"Open Files...", [] {
    auto const files = PickPaths(H()->hwnd(), false, true);
    std::vector<std::string> paths;
    paths.reserve(files.size());
    for (auto const& file : files) paths.push_back(vw::Narrow(file));
    if (!paths.empty()) Ctl().openPaths(paths);
  });
  open->a11y.name = L"Open Audio Files";
  open->tooltip = L"Choose audio files to play";
  openRow->add(open);
  card->add(openRow);
  auto const recoveryRow = std::make_shared<Stack>(false);
  recoveryRow->spacing = 16; recoveryRow->cross = Align::Center;
  auto const recoveryText = DimLabel(L"Restore existing network recovery copies from earlier versions.", 12.5f, 400);
  recoveryText->style.trim = false; recoveryText->flex = 1;
  recoveryRow->add(recoveryText);
  recoveryRow->add(std::make_shared<Button>(L"Track Recovery", [] { ShowTrackRecovery(); }));
  card->add(recoveryRow);
  fold->addSection(card, false, 1);
}

void SettingsPage::buildAbout() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 16);
  card->spacing = 12;
  card->cross = Align::Stretch;
  auto const info = std::make_shared<Stack>(true);
  info->spacing = 2;
  TextStyle title;
  title.size = 15;
  title.weight = 650;
  info->add(std::make_shared<Label>(L"Vaporwave for Windows", title));
  info->add(DimLabel(L"Version 1.0.0", 12.5f, 400));
  card->add(info);
  auto const buttons = std::make_shared<WrapRow>();
  buttons->hGap = 8;
  buttons->vGap = 8;
  auto const licenses = std::make_shared<Button>(L"Licenses", [] { OpenLicenses(); });
  licenses->style.size = 13;
  buttons->add(licenses);
  auto const folder = std::make_shared<Button>(L"Open Data Folder", [] {
    ShellExecuteW(nullptr, L"open", vw::AppDataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  });
  folder->style.size = 13;
  buttons->add(folder);
  card->add(buttons);
  fold->addSection(card, false, 1);
}

}  // namespace cr::settings_detail
