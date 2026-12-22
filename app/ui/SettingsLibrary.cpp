// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SettingsInternal.h"
#include "util/I18n.h"

namespace cr::settings_detail {

void SettingsPage::buildLibrary() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 14;
  card->cross = Align::Stretch;
  card->add(SectionHead(L"\xE838", Tr(L"Library")));
  card->add(DimLabel(Tr(L"Music Folders")));
  m_folderList = std::make_shared<Stack>(true);
  m_folderList->spacing = 6;
  m_folderList->cross = Align::Stretch;
  card->add(m_folderList);
  auto const actions = std::make_shared<Stack>(false);
  actions->spacing = 8;
  actions->cross = Align::Center;
  actions->add(std::make_shared<Button>(
      Tr(L"Add Folder"),
      [] {
        auto dirs = PickPaths(H()->hwnd(), true, false);
        if (!dirs.empty()) Ctl().addLibraryFolder(vw::Narrow(dirs[0]));
      },
      true));
  actions->add(std::make_shared<Button>(
      Tr(L"Rescan"),
      [] {
        Ctl().lib.setFolders(Ctl().user.settings.folders);
        Ctl().lib.rescan(false);
        H()->showToast(Tr(L"Scanning your library..."));
      },
      false));
  actions->add(std::make_shared<Button>(
      Tr(L"Rebuild from Scratch"),
      [] {
        ShowDialog(Tr(L"Rebuild library?"),
                   Tr(L"Every file is read again. This can take a minute for big libraries."),
                   {{.label = Tr(L"Cancel"), .primary = false, .onClick = nullptr},
                    {.label = Tr(L"Rebuild"), .primary = true, .onClick = [] {
                       Ctl().lib.setFolders(Ctl().user.settings.folders);
                       Ctl().lib.rescan(true);
                       H()->showToast(Tr(L"Rebuilding the library..."));
                     }}});
      },
      false));
  card->add(actions);
  m_scanInfo = DimLabel(L"", 13, 400);
  card->add(m_scanInfo);
  fold->addSection(card, false, 1);
}

void SettingsPage::refreshFolders() {
  m_lastFolders = Ctl().user.settings.folders;
  m_folderList->clearChildren();
  if (m_lastFolders.empty())
    m_folderList->add(
        DimLabel(Tr(L"No folders yet. Add the folder that holds your music."), 14, 400));
  for (const std::string& f : m_lastFolders) {
    auto const row = std::make_shared<Panel>(false, Panel::High, 12.0f);
    row->padding = Insets(14, 4, 6, 4);
    row->cross = Align::Center;
    row->spacing = 12;
    row->add(IconGlyph(L"\xE8B7", 16));
    TextStyle t;
    t.size = 14;
    auto const l = std::make_shared<Label>(vw::Widen(f), t);
    l->flex = 1;
    row->add(l);
    std::string const& path = f;
    auto const rm = std::make_shared<IconButton>(
        L"\xE711", 12.0f, 34.0f, [path = path] { Ctl().removeLibraryFolder(path); }, false,
        L"Segoe Fluent Icons");
    rm->a11y.name = Fmt(L"Remove folder {}", vw::Widen(f));
    rm->tooltip = Tr(L"Remove folder");
    row->add(rm);
    m_folderList->add(row);
  }
  m_lastScan = L"";
  updateScanInfo();
  invalidateLayout();
}

void SettingsPage::updateScanInfo() {
  std::string s;
  if (Ctl().lib.scanning())
    s = Fmt("Scanning... {} / {}", Ctl().lib.scanDone(), Ctl().lib.scanTotal());
  else
    s = TrN(static_cast<long long>(Ctl().snap ? Ctl().snap->tracks.size() : 0),
            "{} song in your library", "{} songs in your library");
  std::wstring const w = vw::Widen(s);
  if (w != m_lastScan) {
    m_lastScan = w;
    m_scanInfo->setTextNoLayout(w);
  }
}

}  // namespace cr::settings_detail
