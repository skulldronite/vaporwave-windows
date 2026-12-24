// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Typing into a field after a finger tap, and with the controller keyboard.
#include "UiTestSupport.h"
#include "ui/ControllerKeyboard.h"
#include "ui/TextInput.h"

#include <memory>

namespace vw::tests {
namespace {
using namespace cr;

std::shared_ptr<TextInput> Field(UiSession& session) {
  auto const field = std::make_shared<TextInput>(L"Search");
  session.window.setRoot(field);
  field->arrange({.w = 400, .h = 40});
  return field;
}
}  // namespace

void TappedFieldAcceptsTyping() {
  UiSession session;
  auto const field = Field(session);
  // what a tap delivers: the finger goes down and up, with no real mouse button behind it
  PointerEvent tap{.type = PointerEvent::Down, .pos = {.x = 60, .y = 20}, .button = 1};
  tap.touch = true;
  field->pointer(tap);
  tap.type = PointerEvent::Up;
  field->pointer(tap);
  field->character(L'a');
  Check(field->text() == L"a", "a tapped field accepts what the touch keyboard types");
}

void ControllerKeyboardButtons() {
  UiSession session;
  auto const field = Field(session);
  field->setText(L"ab");
  Check(!session.window.padButton(vw::PadButton::X), "buttons keep their jobs without a keyboard");
  ShowControllerKeyboard(field, nullptr);
  auto const press = [&session](vw::PadButton button) {
    Check(session.window.padButton(button), "the keyboard uses the button");
  };
  press(vw::PadButton::X);  // backspace
  press(vw::PadButton::Y);  // space
  press(vw::PadButton::Y);
  press(vw::PadButton::X);
  press(vw::PadButton::LB);  // caret left, over the space
  press(vw::PadButton::X);   // removes the a
  Check(!session.window.padButton(vw::PadButton::A), "A still presses the highlighted key");
  press(vw::PadButton::Start);
  Check(field->text() == L" ", "Done keeps what the buttons typed");
  Check(session.window.uiaPopups().empty(), "Done closes the keyboard");
}

}  // namespace vw::tests
