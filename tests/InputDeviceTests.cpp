// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "ui/ControllerKeyboard.h"
#include "ui/Controls.h"
#include "ui/ExportWaveform.h"
#include "ui/QueueRowControls.h"
#include "ui/Scroll.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <array>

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
    Check(apartment.ok(), "input apartment");
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "input test window");
  }
  ~Session() {
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
  }
  void touch(PointerEvent::Type type, float x, float y, bool cancel = false) {
    window.touchEvent(type, {.x = x * window.scale(), .y = y * window.scale()}, cancel);
  }
};
void TouchScrollAndTap() {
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
  s.touch(PointerEvent::Down, 40, 25);
  Check(clicks == 0, "touch contact defers activation until gesture is known");
  s.touch(PointerEvent::Up, 40, 25);
  Check(clicks == 1, "tap activates exactly once");
  s.touch(PointerEvent::Down, 40, 200);
  s.touch(PointerEvent::Move, 40, 100);
  s.touch(PointerEvent::Up, 40, 100);
  Check(scroll->offset() > 90 && clicks == 1, "swipe scrolls without playing a track");
  scroll->scrollTo(0, false);
  s.touch(PointerEvent::Down, 40, 20);
  s.touch(PointerEvent::Move, 40, 70);
  s.touch(PointerEvent::Up, 40, 20);
  Check(clicks == 1, "boundary swipe never turns back into a tap");
  s.touch(PointerEvent::Down, 40, 25);
  s.touch(PointerEvent::Up, 40, 25, true);
  Check(clicks == 1, "cancelled touch never activates");
}
void DirectTouchAndCancel() {
  Session s;
  auto const scroll = std::make_shared<ScrollView>();
  auto const content = std::make_shared<Stack>(true);
  auto const slider = std::make_shared<Slider>();
  slider->height = 40;
  content->cross = Align::Stretch;
  content->add(slider);
  content->add(std::make_shared<Spacer>(0.0f, 900.0f));
  scroll->setContent(content);
  s.window.setRoot(scroll);
  scroll->arrange({.w = 400, .h = 300});
  Check(slider->bounds().w > 350, "slider fixture has a real touch target");
  s.touch(PointerEvent::Down, 100, 20);
  s.touch(PointerEvent::Move, 300, 20);
  Check(slider->dragging() && slider->value() > .7f, "touch owns slider drag");
  float const value = slider->value();
  s.touch(PointerEvent::Up, 300, 20, true);
  Check(!slider->dragging() && slider->value() == value && scroll->offset() == 0,
        "capture cancellation clears drag without jumping or scrolling");
}
void ControllerFocusAndModal() {
  Session s;
  int count = 0, commands = 0;
  auto const root = std::make_shared<Widget>();
  auto const first = std::make_shared<Button>(L"One", [&] { ++count; });
  auto const right = std::make_shared<Button>(L"Two", [&] { ++count; });
  auto const slider = std::make_shared<Slider>();
  root->add(first);
  root->add(right);
  root->add(slider);
  s.window.setRoot(root);
  root->arrange({.w = 500, .h = 300});
  first->arrange({.x = 20, .y = 20, .w = 100, .h = 40});
  right->arrange({.x = 150, .y = 20, .w = 100, .h = 40});
  slider->arrange({.x = 20, .y = 100, .w = 240, .h = 40});
  s.window.setFocus(first.get());
  s.window.padAction(PadAction::Right);
  Check(s.window.focus() == right.get() && s.window.focusVisible(), "spatial controller focus");
  s.window.padAction(PadAction::Accept);
  Check(count == 1, "controller A invokes selected control once");
  s.window.setFocus(slider.get());
  s.window.padAction(PadAction::Right);
  Check(slider->value() > 0 && s.window.focus() == slider.get(), "focused slider adjusts");
  s.window.onPadCommand = [&](PadAction) { ++commands; };
  auto const modal = std::make_shared<Stack>(true);
  modal->width = 200;
  auto const cancel = std::make_shared<Button>(L"Cancel", [] {});
  modal->add(cancel);
  s.window.showPopup(modal, {.x = -1, .y = -1}, true);
  s.window.padAction(PadAction::Next);
  Check(commands == 0, "controller track commands cannot leak through modal");
  s.window.padAction(PadAction::PlayPause);
  Check(commands == 1, "Play / pause still works while a dialog is open");
  s.window.padAction(PadAction::Back);
  Check(s.window.uiaPopups().empty() && s.window.focus() == slider.get(),
        "Back restores prior focus");
}
void RepeatAndGeometry() {
  InputRepeat repeat;
  Check(repeat.update(1, 1, 0) == 1, "navigation leading edge");
  Check(repeat.update(1, 1, 200) == 0, "hold delay");
  Check(repeat.update(1, 1, 381) == 1, "navigation repeats");
  repeat.reset();
  Check(repeat.update(16, 0, 1000) == 16 && repeat.update(16, 0, 1500) == 0,
        "activation never repeats while held");
  repeat.reset(16);
  Check(repeat.update(16, 0, 2000) == 0, "held button suppressed after focus regain");
  Check(StickDirection(9000) == 0 && StickDirection(-20000) == -1, "stick drift dead zone");
  std::array<Rect, 2> targets{{{.x = 110, .w = 40, .h = 40}, {.y = 80, .w = 40, .h = 40}}};
  Check(DirectionalTarget(targets, {.w = 40, .h = 40}, 1, 0) == 0,
        "direction ignores behind controls");
}
void WaveformAndQueue() {
  Session s;
  auto const waveform = std::make_shared<ExportWaveform>();
  waveform->duration = 100;
  waveform->start = 0;
  waveform->end = 100;
  waveform->zoom = 4;
  s.window.setRoot(waveform);
  waveform->arrange({.w = 400, .h = 164});
  int seeks = 0;
  waveform->seek = [&](double) { ++seeks; };
  s.touch(PointerEvent::Down, 200, 60);
  s.touch(PointerEvent::Move, 120, 60);
  s.touch(PointerEvent::Up, 120, 60);
  Check(seeks == 0, "zoomed touch pans instead of scrubbing");
  s.touch(PointerEvent::Down, 200, 60);
  s.touch(PointerEvent::Up, 200, 60);
  Check(seeks == 1, "waveform tap still seeks");
  auto const grip = std::make_shared<now_playing_detail::QueueGrip>();
  int movement = 0;
  grip->onStep = [&](int step) { movement += step; };
  s.window.setRoot(grip);
  grip->arrange({.w = 40, .h = 40});
  s.window.setFocus(grip.get());
  s.window.padAction(PadAction::Accept);
  s.window.padAction(PadAction::Down);
  Check(movement == 1, "queue controller Move mode reorders");
  s.window.padAction(PadAction::Back);
  Check(!grip->key({.vk = VK_DOWN}), "Back exits queue Move mode");
}
void VirtualScrollAndKeyboard() {
  Session s;
  int clicks = 0;
  auto const scroll = std::make_shared<ScrollView>();
  auto const list = std::make_shared<VirtualItems>();
  list->itemHeight = 50;
  list->create = [&] { return std::make_shared<Button>(L"Track", [&] { ++clicks; }); };
  list->bind = [](Widget&, int) {};
  list->setCount(100);
  scroll->setContent(list);
  s.window.setRoot(scroll);
  scroll->arrange({.w = 400, .h = 300});
  s.window.setFocus(list->realized(0));
  s.touch(PointerEvent::Down, 40, 25);
  s.touch(PointerEvent::Move, 40, -700);
  s.touch(PointerEvent::Move, 40, -800);
  s.touch(PointerEvent::Up, 40, -800);
  Check(scroll->offset() > 800 && clicks == 0 && s.window.focus() == nullptr,
        "virtual row retirement preserves swipe and clears stale focus");
  scroll->scrollTo(0, false);
  auto* pinned = list->realized(0);
  s.window.setFocus(pinned);
  s.window.capture(pinned);
  scroll->scrollTo(1000, false);
  Check(list->realized(0) == pinned, "captured virtual row survives edge auto-scroll");
  s.window.capture(nullptr);
  scroll->scrollTo(1100, false);
  Check(list->realized(0) == nullptr && s.window.focus() == nullptr,
        "released offscreen row can be retired safely");
  auto const parent = std::make_shared<Stack>(true);
  parent->width = 300;
  auto const field = std::make_shared<TextInput>(L"Title");
  field->setText(L"Original");
  parent->add(field);
  s.window.showPopup(parent, {.x = -1, .y = -1}, true);
  ShowControllerKeyboard(field, parent);
  Check(s.window.uiaPopups().size() == 2, "controller keyboard overlays its parent editor");
  s.window.padAction(PadAction::Back);
  Check(s.window.uiaPopups().size() == 1 && field->text() == L"Original",
        "keyboard cancellation preserves parent dialog and text");
  s.window.closePopups();
}
}  // namespace
std::span<const Case> InputDeviceCases() {
  static constexpr Case cases[] = {
      {.name = "touch scrolling and taps", .run = TouchScrollAndTap},
      {.name = "direct touch and cancellation", .run = DirectTouchAndCancel},
      {.name = "controller focus and modal routing", .run = ControllerFocusAndModal},
      {.name = "controller repeat and geometry", .run = RepeatAndGeometry},
      {.name = "waveform and queue gestures", .run = WaveformAndQueue},
      {.name = "virtual scrolling and keyboard cancellation", .run = VirtualScrollAndKeyboard},
      {.name = "recycled rows drop hover", .run = RecycledRowHoverChecks},
      {.name = "cancelled scroll bar drag", .run = CancelledScrollDragChecks},
      {.name = "touch leaves no hover", .run = TouchHoverChecks},
      {.name = "a mouse cursor cannot steal a touch drag", .run = TouchScrollBarChecks},
      {.name = "seek bar glides between songs", .run = SeekGlideChecks},
      {.name = "a tapped field accepts typing", .run = TappedFieldAcceptsTyping},
      {.name = "controller keyboard buttons", .run = ControllerKeyboardButtons}};
  return cases;
}
}  // namespace vw::tests
