// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ControllerKeyboard.h"

#include "ui/ArtDialogWidgets.h"
#include "ui/Panels.h"
#include "util/I18n.h"

#include <cwctype>

namespace cr {
namespace {
class KeyboardCard : public art_detail::ModalCard {
 public:
  KeyboardCard() : ModalCard(Tr(L"Enter Text"), 540.0f) {}
  std::function<void()> cancel, backspace, space, shift, done;
  std::function<void(UINT)> moveCaret;
  // The same buttons as the Windows gamepad keyboard, whatever the player has bound them to.
  bool padButton(vw::PadButton button) override {
    switch (button) {
      case vw::PadButton::X:
        backspace();
        return true;
      case vw::PadButton::Y:
        space();
        return true;
      case vw::PadButton::L3:
        shift();
        return true;
      case vw::PadButton::Start:
        done();
        return true;
      case vw::PadButton::LB:
        moveCaret(VK_LEFT);
        return true;
      case vw::PadButton::RB:
        moveCaret(VK_RIGHT);
        return true;
      default:
        return false;
    }
  }
  bool padRepeats(vw::PadButton button) const override {
    return button == vw::PadButton::X || button == vw::PadButton::LB || button == vw::PadButton::RB;
  }
  bool captureKey(const KeyEvent& event) override {
    if (event.vk != VK_ESCAPE) return false;
    if (cancel) cancel();
    return true;
  }
};
}  // namespace
void ShowControllerKeyboard(const std::shared_ptr<TextInput>& input,
                            const std::shared_ptr<Widget>& parent) {
  auto const card = std::make_shared<KeyboardCard>();
  card->shareModalBackdrop = true;
  auto const draft = std::make_shared<TextInput>(input->a11y.name);
  draft->searchIcon = false;
  draft->controllerKeyboard = false;
  draft->inputKind = input->inputKind;
  draft->searchStyle = true;  // the search box's letter animation
  draft->keepCaret = true;
  draft->setText(input->text());
  draft->caretToEnd();
  card->add(draft);
  auto const shifted = std::make_shared<bool>(false);
  std::vector<std::shared_ptr<Button>> letters;
  for (const auto* rowText : {L"1234567890", L"qwertyuiop", L"asdfghjkl-", L"zxcvbnm,.'"}) {
    auto const row = std::make_shared<Stack>(false);
    row->spacing = 5;
    row->cross = Align::Stretch;
    for (const auto* key = rowText; (*key) != 0u; ++key) {
      wchar_t const value = *key;
      auto const button = std::make_shared<Button>(std::wstring(1, value), [draft, shifted, value] {
        draft->character(*shifted ? static_cast<wchar_t>(std::towupper(value)) : value);
      });
      button->width = 44;
      button->height = 36;
      letters.push_back(button);
      row->add(button);
    }
    card->add(row);
  }
  auto const toggleShift = [shifted, letters] {
    *shifted = !*shifted;
    for (auto const& button : letters) {
      wchar_t c = button->a11y.name.empty() ? L' ' : button->a11y.name.front();
      c = static_cast<wchar_t>(*shifted ? std::towupper(c) : std::towlower(c));
      button->setLabel(std::wstring(1, c));
    }
  };
  auto const close = [parent] {
    if (parent)
      H()->closePopupsAfter(parent.get());
    else
      H()->closePopups();
  };
  auto const finish = [input, draft, close] {
    auto const text = draft->text();
    input->setText(text);
    input->caretToEnd();
    close();
    if (input->onChange) input->onChange(text);
  };
  card->shift = toggleShift;
  card->space = [draft] { draft->character(L' '); };
  card->backspace = [draft] { draft->character(L'\b'); };
  card->moveCaret = [draft](UINT arrow) { draft->key(KeyEvent{.vk = arrow}); };
  card->done = finish;
  card->cancel = close;
  // Each action names its button; the arrows say which bumpers move the caret.
  auto const badge = [](const std::wstring& label, const wchar_t* button) {
    return label + L"  (" + button + L")";
  };
  auto const actions = std::make_shared<Stack>(false);
  actions->spacing = 6;
  actions->add(std::make_shared<Button>(badge(Tr(L"Shift"), L"L3"), toggleShift));
  actions->add(std::make_shared<Button>(badge(Tr(L"Space"), L"Y"), card->space));
  actions->add(std::make_shared<Button>(badge(Tr(L"Backspace"), L"X"), card->backspace));
  actions->add(std::make_shared<Button>(badge(Tr(L"Done"), L"Start"), finish, true));
  card->add(actions);
  card->add(DimLabel(L"\x25C0 LB      RB \x25B6", 12.5f, 600));
  H()->showPopup(card, {.x = -1, .y = -1}, true);
  H()->setFocus(letters.front().get());
}
}  // namespace cr
