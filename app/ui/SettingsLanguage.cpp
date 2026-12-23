// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/LanguagePicker.h"
#include "ui/LanguageRow.h"
#include "ui/SettingsInternal.h"
#include "util/I18n.h"

namespace cr::settings_detail {

// The card right under Appearance: the language in use, and a click opens the list of languages.
void SettingsPage::buildLanguage() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 12;
  card->cross = Align::Stretch;
  card->add(SectionHead(L"\xE774", Tr(L"Language")));
  card->add(std::make_shared<LanguageRow>(vw::CurrentLanguage(), LanguageRow::Look::Tile,
                                          [] { ShowLanguagePicker(); }));
  fold->addSection(card, false, 0);
}

}  // namespace cr::settings_detail
