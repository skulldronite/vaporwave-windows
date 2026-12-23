// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/LanguagePicker.h"

#include "core/App.h"
#include "core/Language.h"
#include "ui/Icons.h"
#include "ui/LanguageRow.h"
#include "ui/Panels.h"
#include "ui/Scroll.h"
#include "util/I18n.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <string>

namespace cr {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto kCloseTime = std::chrono::milliseconds(170);  // the dialog's fade-out is 120 ms

// Waits for the dialog to finish fading out, then switches the language. The wait is a chain of
// deferred calls so nothing runs while a button of the closing dialog is still handling its click.
void SwitchAfterClose(const std::string& code, Clock::time_point when) {
  H()->defer([code = code, when = when] {
    if (Clock::now() < when)
      SwitchAfterClose(code, when);
    else
      ChangeLanguage(code);
  });
}

class LanguagePicker : public Panel {
 public:
  LanguagePicker() : Panel(true) {
    padding = Insets(20);
    spacing = 12;
    cross = Align::Stretch;
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Language");
    dismissOnBackdrop = true;
    add(SectionHead(L"\xE774", a11y.name));
    add(DimLabel(Tr(L"Choose the language Vaporwave uses."), 12.5f, 400));
    m_scroll = std::make_shared<ScrollView>();
    m_scroll->flex = 1;
    auto const rows = std::make_shared<Stack>(true);
    rows->spacing = 6;
    rows->cross = Align::Stretch;
    for (const vw::Language& language : vw::Languages()) {
      std::string const code = language.code;
      auto const row = std::make_shared<LanguageRow>(language, LanguageRow::Look::Entry,
                                                     [code = code] { choose(code); });
      bool const current = code == vw::CurrentLanguage().code;
      row->setChosen(current);
      if (current) m_current = row;
      rows->add(row);
    }
    m_scroll->setContent(rows);
    add(m_scroll);
    auto const actions = std::make_shared<Stack>(false);
    actions->add(std::make_shared<Spacer>(0.0f, 0.0f, 1.0f));
    actions->add(std::make_shared<Button>(Tr(L"Cancel"), [] { H()->closePopups(); }));
    add(actions);
  }
  Size measure(Size avail) override {
    return {.w = std::min(460.0f, avail.w - 32), .h = std::min(640.0f, avail.h - 80)};
  }
  // The language in use gets the focus, so a controller or keyboard starts there.
  void focusCurrent() {
    auto const self = std::weak_ptr<Widget>(shared_from_this());
    H()->defer([self, this] {
      if (!self.expired() && m_current) H()->setFocus(m_current.get());
    });
  }

 private:
  static void choose(const std::string& code) {
    H()->closePopups();
    if (code != vw::CurrentLanguage().code) SwitchAfterClose(code, Clock::now() + kCloseTime);
  }
  std::shared_ptr<ScrollView> m_scroll;
  std::shared_ptr<LanguageRow> m_current;
};
}  // namespace

void ShowLanguagePicker() {
  auto const picker = std::make_shared<LanguagePicker>();
  H()->showPopup(picker, Point{.x = -1, .y = -1}, true);
  picker->focusCurrent();
}
}  // namespace cr
