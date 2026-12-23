// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// The Licenses page: the notice every user should read, then every third-party component with its
// full license text in a section that opens and closes.
#include "core/App.h"
#include "ui/LicenseData.h"
#include "ui/Panels.h"
#include "ui/Reveal.h"
#include "ui/SelectableText.h"
#include "util/I18n.h"

namespace cr {

namespace {

// One component: a header that opens and closes the section, and under it what the component is
// used for and its full license.
class LicenseSection : public Panel {
 public:
  explicit LicenseSection(const LicenseEntry& entry) : Panel(true, Container, 14), m_entry(entry) {
    cross = Align::Stretch;
    auto const header = std::make_shared<ClickPanel>();
    header->padding = Insets(18, 12);
    header->spacing = 12;
    header->cross = Align::Center;
    header->a11y.name = entry.name;
    auto const names = std::make_shared<Stack>(true);
    names->flex = 1;
    names->spacing = 1;
    TextStyle title;
    title.size = 15;
    title.weight = 650;
    names->add(std::make_shared<Label>(entry.name, title));
    std::wstring detail = entry.license;
    if (entry.version[0] != L'\0') detail = Fmt(L"Version {}  -  {}", entry.version, detail);
    names->add(DimLabel(detail, 12.5f, 400));
    header->add(names);
    TextStyle chevron;
    chevron.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                      : L"Segoe MDL2 Assets";
    chevron.size = 13;
    chevron.trim = false;
    m_chevron = std::make_shared<Label>(L"\xE70D", chevron, true);
    header->add(m_chevron);
    header->onClick = [this] { toggle(); };
    add(header);

    m_body = std::make_shared<Stack>(true);
    m_body->padding = Insets(18, 10, 18, 16);
    m_body->spacing = 10;
    m_body->cross = Align::Stretch;
    m_body->add(DimLabel(Tr(entry.use), 13.5f, 400));
    m_text = std::make_shared<SelectableText>(L"");
    m_text->style.family = L"Consolas";
    m_text->style.size = 12.5f;
    m_text->a11y.name = Fmt(L"{} license text", entry.name);
    m_body->add(m_text);
    m_reveal = std::make_shared<Reveal>(m_body);
    add(m_reveal);
  }

  void paint(Painter& p) override {
    if (m_reveal->update()) invalidateLayout();
    Panel::paint(p);
  }

 private:
  void toggle() {
    m_open = !m_open;
    if (m_open && m_text->text().empty()) m_text->setContent(LicenseText(m_entry.resource));
    m_reveal->setOpen(m_open);
    m_chevron->setText(m_open ? L"\xE70E" : L"\xE70D");
    invalidateLayout();
  }
  LicenseEntry m_entry;
  std::shared_ptr<Stack> m_body;
  std::shared_ptr<Reveal> m_reveal;
  std::shared_ptr<Label> m_chevron;
  std::shared_ptr<SelectableText> m_text;
  bool m_open = false;
};

std::shared_ptr<Panel> Card() {
  auto const card = std::make_shared<Panel>(true);
  card->padding = Insets(22, 18, 22, 20);
  card->spacing = 12;
  card->cross = Align::Stretch;
  return card;
}

class LicensesPage : public Page {
 public:
  explicit LicensesPage(std::function<void()> back) {
    a11y.name = Tr(L"Licenses page");
    auto const head = std::make_shared<Stack>(false);
    head->padding = Insets(28, 22, 28, 6);
    head->spacing = 12;
    head->cross = Align::Center;
    auto const backButton = std::make_shared<IconButton>(L"\xE72B", 18.0f, 40.0f, std::move(back),
                                                         false, L"Segoe Fluent Icons");
    backButton->a11y.name = Tr(L"Back");
    backButton->tooltip = Tr(L"Back");
    head->add(backButton);
    auto const titles = std::make_shared<Stack>(true);
    titles->spacing = 2;
    TextStyle title;
    title.size = 28;
    title.weight = 700;
    title.trim = false;
    titles->add(std::make_shared<Label>(Tr(L"Licenses"), title));
    titles->add(
        DimLabel(Tr(L"What Vaporwave is built from, and the terms that come with it"), 13.5f, 400));
    head->add(titles);
    add(head);

    auto const scroll = std::make_shared<ScrollView>();
    scroll->flex = 1;
    auto const column = std::make_shared<Stack>(true);
    column->padding = Insets(28, 0, 28, 36);
    column->cross = Align::Stretch;
    auto const fold = std::make_shared<FoldGrid>();
    fold->minTwoColumn = 1e9f;  // always one column
    fold->singleMax = 960;
    fold->gap = 12;
    column->add(fold);
    scroll->setContent(column);
    add(scroll);

    auto const notice = Card();
    notice->add(SectionHead(L"\xE946", Tr(L"Please Read")));
    notice->add(std::make_shared<SelectableText>(LicenseText(kDisclaimerResource)));
    fold->addSection(notice);
    fold->addSection(Heading(L"Vaporwave"));
    fold->addSection(std::make_shared<LicenseSection>(LicenseEntry{
        .name = L"Vaporwave",
        .version = L"1.0.0",
        .license = L"BSD 3-Clause",
        .use =
            TrNoop(L"Copyright (c) 2026 Vishan Karunaratne (skulldronite). "
                   L"Use, modify and redistribute Vaporwave's original source code, including in "
                   L"closed-source products, under the conditions below. Third-party components "
                   L"retain their own licenses."),
        .resource = kVaporwaveLicenseResource}));
    fold->addSection(Heading(Tr(L"Software and Fonts in Vaporwave")));
    for (const LicenseEntry& entry : LicenseEntries())
      fold->addSection(std::make_shared<LicenseSection>(entry));
    fold->addSection(Heading(Tr(L"Parts of Windows (used, Not Included)")));
    auto const system = Card();
    for (const SystemPart& part : SystemParts()) {
      TextStyle name;
      name.size = 14;
      name.weight = 650;
      name.trim = false;
      system->add(std::make_shared<Label>(part.name, name));
      system->add(DimLabel(Tr(part.note), 13, 400));
    }
    fold->addSection(system);
  }

 private:
  static std::shared_ptr<Widget> Heading(const std::wstring& text) {
    auto const label = DimLabel(text, 13, 700);
    label->margin = Insets(6, 10, 0, 0);
    return label;
  }
};

}  // namespace

std::shared_ptr<Page> MakeLicensesPage(std::function<void()> back) {
  return std::make_shared<LicensesPage>(std::move(back));
}

}  // namespace cr
