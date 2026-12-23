// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TimeEditor.h"

#include "ui/ArtDialogWidgets.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>

namespace cr {
std::wstring FormatTrimTime(double seconds) {
  seconds = std::max(0.0, seconds);
  auto const total = std::llround(seconds * 1000.0);
  return std::format(L"{}:{:02}.{:03}", total / 60000, (total / 1000) % 60, total % 1000);
}

bool ParseTrimTime(const std::wstring& text, double& seconds) {
  int minutes = 0;
  double rest = 0;
  wchar_t extra = 0;
  if (swscanf_s(text.c_str(), L"%d:%lf%lc", &minutes, &rest, &extra, 1) == 2 && minutes >= 0 &&
      rest >= 0) {
    seconds = minutes * 60.0 + rest;
    return true;
  }
  if (swscanf_s(text.c_str(), L"%lf%lc", &rest, &extra, 1) == 1 && rest >= 0) {
    seconds = rest;
    return true;
  }
  return false;
}

namespace {
class TimeCard : public art_detail::ModalCard {
 public:
  TimeCard(const std::wstring& title, double start) : ModalCard(title, 380.0f), draft(start) {}
  std::function<void()> cancel;
  bool captureKey(const KeyEvent& event) override {
    if (event.vk != VK_ESCAPE) return false;
    if (cancel) cancel();
    return true;
  }
  double draft;
};
}  // namespace

void ShowTimeEditor(const std::shared_ptr<TextInput>& field, const std::shared_ptr<Widget>& parent,
                    double maxSeconds) {
  double start = 0;
  if (!ParseTrimTime(field->text(), start)) start = 0;
  auto const card =
      std::make_shared<TimeCard>(field->a11y.name, std::clamp(start, 0.0, maxSeconds));
  card->shareModalBackdrop = true;
  TextStyle big;
  big.size = 30;
  big.weight = 600;
  big.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  auto const value = std::make_shared<Label>(FormatTrimTime(card->draft), big);
  card->add(value);
  auto const typed = std::make_shared<std::wstring>();  // digits being typed on the number pad
  auto const show = [card = card.get(), value] { value->setText(FormatTrimTime(card->draft)); };
  auto const nudges = std::make_shared<Stack>(false);
  nudges->spacing = 6;
  nudges->cross = Align::Stretch;
  struct Step {
    const wchar_t* label;
    double seconds;
  };
  for (Step const step :
       {Step{.label = L"-10s", .seconds = -10}, Step{.label = L"-1s", .seconds = -1},
        Step{.label = L"-.1", .seconds = -0.1}, Step{.label = L"+.1", .seconds = 0.1},
        Step{.label = L"+1s", .seconds = 1}, Step{.label = L"+10s", .seconds = 10}}) {
    auto const button = std::make_shared<Button>(step.label, [=, card = card.get()] {
      typed->clear();
      card->draft = std::clamp(card->draft + step.seconds, 0.0, maxSeconds);
      show();
    });
    button->width = 56;
    button->height = 40;
    nudges->add(button);
  }
  card->add(nudges);
  for (const auto* const rowText : {L"789", L"456", L"123", L":0."}) {
    auto const row = std::make_shared<Stack>(false);
    row->spacing = 6;
    for (auto const* key = rowText; (*key) != 0u; ++key) {
      wchar_t const c = *key;
      auto const button = std::make_shared<Button>(std::wstring(1, c), [=, card = card.get()] {
        if (c == L':' || c == L'.') {
          *typed += c;
          return;
        }
        *typed += c;
        double seconds = 0;
        if (ParseTrimTime(*typed, seconds)) card->draft = std::clamp(seconds, 0.0, maxSeconds);
        show();
      });
      button->width = 56;
      button->height = 40;
      row->add(button);
    }
    card->add(row);
  }
  auto const actions = std::make_shared<Stack>(false);
  actions->spacing = 6;
  actions->add(std::make_shared<Button>(Tr(L"Clear"), [=, card = card.get()] {
    typed->clear();
    card->draft = 0;
    show();
  }));
  auto const close = [parent] {
    if (parent)
      H()->closePopupsAfter(parent.get());
    else
      H()->closePopups();
  };
  card->cancel = close;
  auto const done = std::make_shared<Button>(
      Tr(L"Done"),
      [field, card = card.get(), close] {
        std::wstring const text = FormatTrimTime(card->draft);
        close();
        field->setText(text);
        field->caretToEnd();
        if (field->onChange) field->onChange(text);
        if (field->onSubmit) field->onSubmit(text);
      },
      true);
  actions->add(done);
  card->add(actions);
  H()->showPopup(card, {.x = -1, .y = -1}, true);
  H()->setFocus(done.get());
}
}  // namespace cr
