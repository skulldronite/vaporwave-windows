// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ArtDialogWidgets.h"
#include "ui/BackupDialog.h"
#include "ui/Scroll.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <memory>
#include <sstream>

namespace cr::backup_detail {

ChoiceCard::ChoiceCard(const std::wstring& title, const std::wstring& detail) {
  padding = Insets(14, 12);
  a11y.name = title + L". " + detail;
  auto const text = std::make_shared<Stack>(true);
  text->spacing = 3;
  text->cross = Align::Stretch;
  text->flex = 1;
  auto const head = DimLabel(title, 14, 650);
  head->dim = false;
  head->style.trim = false;
  text->add(head);
  if (!detail.empty()) {
    auto const body = DimLabel(detail, 12.5f, 400);
    body->style.trim = false;
    text->add(body);
  }
  add(text);
}

void ChoiceCard::setChosen(bool chosen) {
  m_chosen.animateTo(chosen ? 1.f : 0.f, 160);
  invalidate();
}

void ChoiceCard::paint(Painter& p) {
  ClickPanel::paint(p);
  float const chosen = m_chosen.value();
  if (chosen > 0.001f) p.strokeRound(localBounds(), radius, 2, WithAlpha(Pal().primary, chosen));
}

namespace {

// Only settings with more than two values can clash, so on/off switches need no name here.
std::wstring SettingLabel(const std::string& name) {
  static const std::pair<const char*, const wchar_t*> kNames[] = {
      {"Theme", TrP(L"Theme")},
      {"Language", TrP(L"Language")},
      {"ArtworkCacheMB", TrP(L"Artwork Cache")},
      {"Volume", TrP(L"Volume")},
      {"Speed", TrP(L"Speed")},
      {"Pitch", TrP(L"Pitch")},
      {"Repeat", TrP(L"Repeat")},
      {"EqualizerBands", TrP(L"Equaliser")}};
  for (auto const& [id, label] : kNames)
    if (name == id) return Tr(label);
  std::wstring const accent = Tr(L"Accent Colour");
  std::wstring const light = Tr(L"Light"), dark = Tr(L"Dark"), custom = Tr(L"Custom");
  if (name == "LightColours") return accent + L" (" + light + L")";
  if (name == "DarkColours") return accent + L" (" + dark + L")";
  if (name == "LightCustomColour") return accent + L" (" + light + L", " + custom + L")";
  if (name == "DarkCustomColour") return accent + L" (" + dark + L", " + custom + L")";
  if (name == "VisualizerResonance") return Tr(L"Visualizer Tuner") + L" (Resonance)";
  if (name == "VisualizerAlternative") return Tr(L"Visualizer Tuner") + L" (Alternative)";
  for (size_t i = 0; i < vw::kShortcutActions; ++i)
    if (name == std::string("Shortcut.") + vw::ShortcutId(i))
      return Fmt(L"Keyboard shortcut: {}", Tr(vw::ShortcutName(i)));
  for (size_t i = 0; i < vw::kPadCommands; ++i)
    if (name == std::string("Controller.") + vw::PadCommandId(i))
      return Fmt(L"Controller button: {}", Tr(vw::PadCommandName(i)));
  if (name.starts_with("SpeedPreset")) return Fmt(L"Speed preset {}", vw::Widen(name.substr(11)));
  return vw::Widen(name);
}

std::wstring KeyText(const std::string& bindings) {
  std::istringstream in(bindings);
  std::wstring out;
  for (std::string word; in >> word;) {
    size_t const digits = word.find_first_of("0123456789");
    if (digits == std::string::npos) return vw::Widen(bindings);
    uint32_t key = 0;
    std::from_chars(word.data() + digits, word.data() + word.size(), key);
    wchar_t name[64] = {};
    UINT const scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
    GetKeyNameTextW(std::bit_cast<LONG>(scan << 16U), name, 64);
    out += (out.empty() ? L"" : L", ") + vw::Widen(word.substr(0, digits)) + name;
  }
  return out;
}

// The file's words, as this language says them. Empty when a value is not worth showing.
std::wstring ValueText(const std::string& name, const std::string& value) {
  if (name.starts_with("Shortcut.")) return value == "None" ? L"-" : KeyText(value);
  if (name.starts_with("Controller.")) {
    for (size_t i = 0; i < vw::kPadButtons; ++i)
      if (value == vw::PadButtonId(i)) return Tr(vw::PadButtonName(i));
  }
  if (name == "Language") {
    int const i = vw::LanguageIndex(value);
    return i < 0 ? Tr(L"System") : vw::Languages()[static_cast<size_t>(i)].nativeName;
  }
  if (name == "EqualizerBands" || name.starts_with("Visualizer")) return {};
  static const std::pair<const char*, const wchar_t*> kWords[] = {
      {"System", TrP(L"System")},   {"Light", TrP(L"Light")},   {"Dark", TrP(L"Dark")},
      {"Default", TrP(L"Default")}, {"Custom", TrP(L"Custom")}, {"Off", TrP(L"Repeat off")},
      {"All", TrP(L"Repeat all")},  {"One", TrP(L"Repeat one")}};
  for (auto const& [word, shown] : kWords)
    if (value == word) return Tr(shown);
  return vw::Widen(value);
}

class ConflictCard : public art_detail::ModalCard {
 public:
  using Done = std::function<void(const std::vector<vw::MergeConflict>&)>;
  ConflictCard(std::vector<vw::MergeConflict> conflicts, Done done)
      : ModalCard(Tr(L"Choose What to Keep"), 620),
        m_conflicts(std::move(conflicts)),
        m_done(std::move(done)) {
    auto const note = DimLabel(
        Tr(L"These were changed both here and in the backup. Everything else is combined."), 13,
        400);
    note->style.trim = false;
    add(note);
    auto const list = std::make_shared<Stack>(true);
    list->spacing = 16;
    list->cross = Align::Stretch;
    for (size_t i = 0; i < m_conflicts.size(); ++i)
      list->add(row(i));
    auto const scroll = std::make_shared<ScrollView>();
    scroll->height = std::min(330.f, 100.f * static_cast<float>(m_conflicts.size()));
    scroll->setContent(list);
    add(scroll);
    add(art_detail::ButtonRow({std::make_shared<Button>(Tr(L"Cancel"), [] { H()->closePopups(); }),
                               std::make_shared<Button>(
                                   Tr(L"Merge"),
                                   [this] {
                                     auto const answers = m_conflicts;
                                     auto const finish = m_done;
                                     H()->closePopups();
                                     finish(answers);
                                   },
                                   true)}));
  }
  bool captureKey(const KeyEvent& e) override {
    if (e.vk != VK_ESCAPE) return false;
    H()->closePopups();
    return true;
  }

 private:
  std::shared_ptr<Stack> row(size_t i) {
    vw::MergeConflict const& c = m_conflicts[i];
    using Kind = vw::MergeConflict::Kind;
    std::wstring title;
    if (c.kind == Kind::Setting)
      title = SettingLabel(c.name);
    else if (c.kind == Kind::EqPreset)
      title = Fmt(L"Equaliser preset: {}", vw::Widen(c.name));
    else
      title = Fmt(L"Playlist picture: {}", vw::Widen(c.name));
    auto const block = std::make_shared<Stack>(true);
    block->spacing = 6;
    block->cross = Align::Stretch;
    auto const head = DimLabel(title, 13, 600);
    head->style.trim = false;
    block->add(head);
    auto const pair = std::make_shared<Stack>(false);
    pair->spacing = 10;
    pair->cross = Align::Stretch;
    auto const value = [&c](const std::string& text) {
      return c.kind == Kind::Setting ? ValueText(c.name, text) : vw::Widen(text);
    };
    auto const mine = std::make_shared<ChoiceCard>(Tr(L"Keep this PC's"), value(c.mine));
    auto const theirs = std::make_shared<ChoiceCard>(Tr(L"Use the backup's"), value(c.theirs));
    mine->flex = theirs->flex = 1;
    mine->setChosen(true);
    auto const choose = [this, i](ChoiceCard& on, ChoiceCard& off, bool backup) {
      m_conflicts[i].takeTheirs = backup;
      on.setChosen(true);
      off.setChosen(false);
    };
    mine->onClick = [choose, a = mine.get(), b = theirs.get()] { choose(*a, *b, false); };
    theirs->onClick = [choose, a = theirs.get(), b = mine.get()] { choose(*a, *b, true); };
    pair->add(mine);
    pair->add(theirs);
    block->add(pair);
    return block;
  }

  std::vector<vw::MergeConflict> m_conflicts;
  Done m_done;
};

}  // namespace

void ShowConflicts(std::vector<vw::MergeConflict> conflicts,
                   std::function<void(const std::vector<vw::MergeConflict>&)> done) {
  H()->showPopup(std::make_shared<ConflictCard>(std::move(conflicts), std::move(done)),
                 {.x = -1, .y = -1}, true);
}

}  // namespace cr::backup_detail
