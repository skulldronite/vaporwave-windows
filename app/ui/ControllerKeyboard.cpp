// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ControllerKeyboard.h"

#include "ui/ArtDialogWidgets.h"
#include "util/I18n.h"

#include <cwctype>

namespace cr {
namespace {
class KeyboardCard : public art_detail::ModalCard {
 public:
  KeyboardCard() : ModalCard(Tr(L"Enter Text"), 540.0f) {}
  std::function<void()> cancel;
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
  auto const actions = std::make_shared<Stack>(false);
  actions->spacing = 6;
  auto const shift = std::make_shared<Button>(Tr(L"Shift"), [shifted, letters] {
    *shifted = !*shifted;
    for (auto const& button : letters) {
      wchar_t c = button->a11y.name.empty() ? L' ' : button->a11y.name.front();
      c = static_cast<wchar_t>(*shifted ? std::towupper(c) : std::towlower(c));
      button->setLabel(std::wstring(1, c));
    }
  });
  actions->add(shift);
  actions->add(std::make_shared<Button>(Tr(L"Space"), [draft] { draft->character(L' '); }));
  actions->add(std::make_shared<Button>(Tr(L"Backspace"), [draft] { draft->character(L'\b'); }));
  auto const close = [parent] {
    if (parent)
      H()->closePopupsAfter(parent.get());
    else
      H()->closePopups();
  };
  card->cancel = close;
  auto const done = std::make_shared<Button>(
      Tr(L"Done"),
      [input, draft, close] {
        auto const text = draft->text();
        input->setText(text);
        input->caretToEnd();
        close();
        if (input->onChange) input->onChange(text);
      },
      true);
  actions->add(done);
  card->add(actions);
  H()->showPopup(card, {.x = -1, .y = -1}, true);
  H()->setFocus(letters.front().get());
}
}  // namespace cr
