// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Controller bindings, acceleration, edge-based focus, focus traps, and touch scroll bars.
#include "TestSupport.h"
#include "library/PadBindings.h"
#include "library/UserData.h"
#include "ui/Controls.h"
#include "ui/InputNavigation.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/TimeEditor.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <array>
#include <string>

namespace vw::tests {
namespace {
using namespace cr;

struct Session {
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;
  ComApartment apartment{COINIT_APARTMENTTHREADED};
  Window window;
  Session() {
    Check(apartment.ok(), "pad test apartment");
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "pad test window");
  }
  ~Session() {
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
  }
  void touch(PointerEvent::Type type, float x, float y) {
    window.touchEvent(type, {.x = x * window.scale(), .y = y * window.scale()}, false);
  }
};

PadBindings Defaults() {
  return DefaultPadBindings();
}
size_t Index(PadCommand command) {
  return static_cast<size_t>(command);
}

void BindingsDefaultsAndSwap() {
  PadBindings bindings = Defaults();
  Check(PadBindingsValid(bindings), "default controller bindings are valid");
  Check(bindings[Index(PadCommand::Accept)] == static_cast<uint8_t>(PadButton::A),
        "A accepts by default");
  Check(bindings[Index(PadCommand::VolumeUp)] == static_cast<uint8_t>(PadButton::RT),
        "right trigger raises the volume by default");
  RebindPad(bindings, PadCommand::Mute, PadButton::X);  // X was Play / pause
  Check(bindings[Index(PadCommand::Mute)] == static_cast<uint8_t>(PadButton::X),
        "the chosen command takes the button");
  Check(bindings[Index(PadCommand::PlayPause)] == static_cast<uint8_t>(PadButton::R3),
        "the displaced command receives the old button");
  Check(PadBindingsValid(bindings), "a swap never leaves a duplicate button");
  bindings[Index(PadCommand::Back)] = bindings[Index(PadCommand::Accept)];
  Check(!PadBindingsValid(bindings), "a duplicated button is invalid");
  bindings = Defaults();
  bindings[0] = static_cast<uint8_t>(kPadButtons);
  Check(!PadBindingsValid(bindings), "an out-of-range button is invalid");
  for (size_t command = 0; command < kPadCommands; ++command)
    Check(!std::wstring_view(PadCommandName(command)).empty() &&
              !std::string_view(PadCommandId(command)).empty(),
          "every command has a name and an id");
  for (size_t button = 0; button < kPadButtons; ++button)
    Check(!std::wstring_view(PadButtonName(button)).empty() &&
              !std::string_view(PadButtonId(button)).empty(),
          "every button has a name and an id");
}

void BindingsPersist() {
  WriteText(TestPath("state.json"), "{}");
  UserData original;
  RebindPad(original.settings.padBindings, PadCommand::PlayPause, PadButton::Y);
  original.save();
  UserData loaded;
  loaded.load();
  Check(loaded.settings.padBindings == original.settings.padBindings,
        "controller bindings survive a save and load");
  WriteText(TestPath("state.json"), R"({"settings":{"padBindings":{"accept":"a","back":"a"}}})");
  UserData damaged;
  damaged.load();
  Check(damaged.settings.padBindings == Defaults(),
        "a duplicated button in the file keeps the defaults");
  WriteText(TestPath("state.json"), "{}");
}

void RepeatAccelerates() {
  InputRepeat repeat;
  int early = 0;
  int late = 0;
  repeat.update(1, 1, 0);
  for (int ms = 1; ms <= 3000; ++ms) {
    int const fired = repeat.update(1, 1, ms) != 0 ? 1 : 0;
    if (ms > 400 && ms <= 1400) early += fired;
    if (ms > 2000) late += fired;
  }
  Check(early > 0, "a held direction repeats");
  Check(late > early + 4, "a held direction speeds up the longer it is held");
  Check(StickScrollSpeed(0) == 0 && StickScrollSpeed(5000) == 0,
        "the scroll stick has a dead zone");
  Check(StickScrollSpeed(32767) <= 1.0f && StickScrollSpeed(32767) > 0.9f,
        "full push scrolls at full speed");
  Check(StickScrollSpeed(18000) < StickScrollSpeed(28000), "a harder push scrolls faster");
}

void NavigationUsesEdges() {
  // a wide row, with a small button under its right end, and a wide row far below
  std::array<Rect, 2> below{
      {{.x = 350, .y = 50, .w = 40, .h = 30}, {.x = 0, .y = 200, .w = 400, .h = 40}}};
  Check(DirectionalTarget(below, {.x = 0, .y = 0, .w = 400, .h = 40}, 0, 1) == 0,
        "down from a wide row reaches the small button under its edge");
  // a small button above a wide row can be reached from the row
  std::array<Rect, 1> above{{{.x = 350, .y = 0, .w = 40, .h = 30}}};
  Check(DirectionalTarget(above, {.x = 0, .y = 50, .w = 400, .h = 40}, 0, -1) == 0,
        "up from a wide row reaches the small button above its edge");
  // beside: the button on the same row beats one that is nearer but on another row
  std::array<Rect, 2> side{
      {{.x = 120, .y = 100, .w = 40, .h = 40}, {.x = 60, .y = 0, .w = 40, .h = 40}}};
  Check(DirectionalTarget(side, {.x = 0, .y = 0, .w = 40, .h = 40}, 1, 0) == 1,
        "right keeps to the same row");
  std::array<Rect, 1> none{{{.x = 0, .y = 100, .w = 40, .h = 40}}};
  Check(DirectionalTarget(none, {.x = 0, .y = 0, .w = 40, .h = 40}, 0, -1) == -1,
        "nothing behind is chosen");
}

void FocusStaysInTrap() {
  Session s;
  auto const root = std::make_shared<Widget>();
  auto const behind = std::make_shared<Button>(L"Behind", [] {});
  auto const panel = std::make_shared<Widget>();
  auto const inside = std::make_shared<Button>(L"Inside", [] {});
  panel->add(inside);
  root->add(behind);
  root->add(panel);
  s.window.setRoot(root);
  root->arrange({.w = 400, .h = 300});
  behind->arrange({.x = 20, .y = 10, .w = 100, .h = 40});
  panel->arrange({.x = 0, .y = 100, .w = 400, .h = 200});
  inside->arrange({.x = 20, .y = 120, .w = 100, .h = 40});
  s.window.setFocus(inside.get());
  s.window.padAction(PadAction::Up);
  Check(s.window.focus() == behind.get(), "without a trap, focus can move to a control above");
  panel->focusTrap = true;
  s.window.setFocus(inside.get());
  s.window.padAction(PadAction::Up);
  Check(s.window.focus() == inside.get(), "a visible focus trap keeps controller focus inside");
  panel->visible = false;
  s.window.setFocus(behind.get());
  s.window.padAction(PadAction::Down);
  Check(s.window.focus() != nullptr, "a hidden trap no longer limits focus");
}

void TextFieldReleasesFocusAtEdges() {
  Session s;
  auto const field = std::make_shared<TextInput>(L"Search");
  s.window.setRoot(field);
  field->arrange({.w = 300, .h = 40});
  field->setText(L"abc");
  field->caretToEnd();
  Check(!field->key({.vk = VK_RIGHT}), "Right at the end of the text moves focus on");
  field->key({.vk = VK_HOME});
  Check(!field->key({.vk = VK_LEFT}), "Left at the start of the text moves focus on");
}

void TouchDragsScrollBar() {
  Session s;
  int clicks = 0;
  auto const scroll = std::make_shared<ScrollView>();
  auto const content = std::make_shared<Stack>(true);
  for (int i = 0; i < 30; ++i) {
    auto const button = std::make_shared<Button>(L"Track", [&] { ++clicks; });
    button->height = 50;
    content->add(button);
  }
  scroll->setContent(content);
  s.window.setRoot(scroll);
  scroll->arrange({.w = 400, .h = 300});
  Check(scroll->touchBarHit({.x = 396, .y = 150}), "the scroll bar gutter is a touch target");
  Check(!scroll->touchBarHit({.x = 100, .y = 150}), "the middle of the list is not");
  s.touch(PointerEvent::Down, 396, 20);
  s.touch(PointerEvent::Move, 396, 150);
  s.touch(PointerEvent::Move, 396, 260);
  s.touch(PointerEvent::Up, 396, 260);
  Check(scroll->offset() > 400, "dragging the bar with a finger scrolls the list");
  Check(clicks == 0, "dragging the bar never presses a row");
}

void LabelStopsListLetters() {
  auto const scroll = std::make_shared<ScrollView>();
  auto const content = std::make_shared<Stack>(true);
  content->add(std::make_shared<Spacer>(0.0f, 3000.0f));
  scroll->setContent(content);
  scroll->arrange({.w = 400, .h = 300});
  Check(scroll->labelStops().empty(), "a list without labels has no stops");
  scroll->bubbleText = [](float offset) {
    return std::wstring(1, static_cast<wchar_t>(L'A' + static_cast<int>(offset / 500) % 26));
  };
  auto const stops = scroll->labelStops();
  Check(stops.size() >= 5 && stops.front().label == L"A" && stops[1].label == L"B",
        "label stops follow the list in order");
  Check(stops[1].offset > 495 && stops[1].offset < 505, "a stop sits where its label begins");
}

void TimeFieldFormatting() {
  Check(FormatTrimTime(65.25) == L"1:05.250", "trim times print as m:ss.mmm");
  double seconds = 0;
  Check(ParseTrimTime(L"1:05.250", seconds) && seconds > 65.249 && seconds < 65.251,
        "trim times read back");
  Check(ParseTrimTime(L"90", seconds) && seconds == 90, "plain seconds are accepted");
  Check(!ParseTrimTime(L"nonsense", seconds), "text is rejected");
}
}  // namespace

std::span<const Case> PadInputCases() {
  static constexpr Case cases[] = {
      {.name = "bindings defaults and swap", .run = BindingsDefaultsAndSwap},
      {.name = "bindings persist", .run = BindingsPersist},
      {.name = "repeat accelerates", .run = RepeatAccelerates},
      {.name = "navigation uses edges", .run = NavigationUsesEdges},
      {.name = "focus stays in trap", .run = FocusStaysInTrap},
      {.name = "text field releases focus", .run = TextFieldReleasesFocusAtEdges},
      {.name = "touch drags scroll bar", .run = TouchDragsScrollBar},
      {.name = "label stops list letters", .run = LabelStopsListLetters},
      {.name = "time field formatting", .run = TimeFieldFormatting}};
  return cases;
}
}  // namespace vw::tests
