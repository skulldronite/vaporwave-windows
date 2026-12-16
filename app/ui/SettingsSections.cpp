#include "ui/SettingsInternal.h"

namespace cr::settings_detail {

void SettingsPage::buildDefaultPlayer() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 12;
  card->cross = Align::Stretch;
  card->add(SectionHead(L"\xE8D6", L"Default player"));
  card->add(DimLabel(
      L"Open MP3, FLAC, WAV, M4A and OGG files with Vaporwave when you double-click them. Windows "
      L"asks you to confirm the choice, so this opens its Default apps page.",
      13.5f, 400));
  auto const b =
      std::make_shared<Button>(L"Set as default player", [] { OpenDefaultAppsSettings(); }, true);
  card->add(b);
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
  description->add(std::make_shared<Label>(L"Audio files", settingTitle));
  description->add(DimLabel(L"Play files without adding a music folder.", 12.5f, 400));
  openRow->add(description);
  auto const open = std::make_shared<Button>(L"Open files...", [] {
    auto const files = PickPaths(H()->hwnd(), false, true);
    std::vector<std::string> paths;
    paths.reserve(files.size());
    for (auto const& file : files) paths.push_back(vw::Narrow(file));
    if (!paths.empty()) Ctl().openPaths(paths);
  });
  open->a11y.name = L"Open audio files";
  open->tooltip = L"Choose audio files to play";
  openRow->add(open);
  card->add(openRow);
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
  auto const folder = std::make_shared<Button>(L"Open data folder", [] {
    ShellExecuteW(nullptr, L"open", vw::AppDataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  });
  folder->style.size = 13;
  buttons->add(folder);
  card->add(buttons);
  fold->addSection(card, false, 1);
}

}  // namespace cr::settings_detail
