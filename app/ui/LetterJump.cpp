// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/LetterJump.h"

#include "ui/ArtDialogWidgets.h"
#include "util/I18n.h"

#include <algorithm>

namespace cr {
namespace {
constexpr size_t kColumns = 7;

// Puts controller focus on the row now at the top of the list, so Up/Down carry on from there.
void FocusFirstRow(const std::shared_ptr<ScrollView>& scroll) {
  Point const probe = scroll->toWindow(Point{.x = scroll->bounds().w / 2, .y = 28});
  for (Widget* w = H()->topWidgetAt(probe); w != nullptr; w = w->parent()) {
    if (!w->focusable) continue;
    H()->setFocus(w);
    return;
  }
}
}  // namespace

void ShowLetterJump(const std::shared_ptr<ScrollView>& scroll) {
  auto const stops = scroll->labelStops();
  if (stops.size() < 2) return;
  auto const card = std::make_shared<art_detail::ModalCard>(Tr(L"Jump To"), 420.0f);
  card->dismissOnBackdrop = true;
  std::wstring const current = scroll->bubbleText(scroll->offset());
  Widget* start = nullptr;
  std::shared_ptr<Stack> row;
  for (size_t i = 0; i < stops.size(); ++i) {
    if (i % kColumns == 0) {
      row = std::make_shared<Stack>(false);
      row->spacing = 6;
      card->add(row);
    }
    auto const button =
        std::make_shared<Button>(stops[i].label, [scroll, offset = stops[i].offset] {
          H()->closePopups();
          scroll->scrollTo(offset, false);
          H()->defer([scroll] { FocusFirstRow(scroll); });
        });
    button->width = 50;
    button->height = 40;
    button->a11y.name = Fmt(L"Jump to {}", stops[i].label);
    if (stops[i].label == current) start = button.get();
    row->add(button);
  }
  H()->showPopup(card, {.x = -1, .y = -1}, true);
  if (start == nullptr) start = row->children().front().get();
  H()->setFocus(start);
}
}  // namespace cr
