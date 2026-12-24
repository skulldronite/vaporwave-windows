// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Hover and drag state that must not outlive its pointer, and the seek bar between two songs.
#include "UiTestSupport.h"
#include "ui/Cards.h"
#include "ui/PlaybackSeekSlider.h"
#include "ui/Scroll.h"

#include <windowsx.h>

#include <functional>
#include <memory>

namespace vw::tests {
namespace {
using namespace cr;

// Draw the next frames `ms` after now: animations are timed from the real clock.
void Advance(double ms) {
  Animator::I().setFrameTime(NowMs() + ms);
  Animator::I().tick();
}

void Mouse(Window const& window, UINT message, float x, float y) {
  LPARAM const at =
      MAKELPARAM(static_cast<int>(x * window.scale()), static_cast<int>(y * window.scale()));
  SendMessageW(window.hwnd(), message, message == WM_LBUTTONDOWN ? MK_LBUTTON : 0, at);
}

class HoverProbe final : public Widget {
 public:
  void hover(bool on) override { lit = on; }
  bool lit = false;
};

void CheckRecycledLooksUntouched(UiSession& session,
                                 std::function<std::shared_ptr<Widget>()> const& create,
                                 std::function<void(Widget&)> const& bind, float height) {
  auto const items = std::make_shared<VirtualItems>();
  items->itemHeight = height;
  items->create = create;
  items->bind = [&bind](Widget& row, int) { bind(row); };
  items->setViewport(0, height);
  items->setCount(1);
  items->arrange({.w = 800, .h = height});
  auto* const row = items->realized(0);
  Check(row != nullptr, "list realizes its first item");
  if (row == nullptr) return;
  UINT const rows = static_cast<UINT>(height);
  Advance(1000);
  auto const untouched = Render(session, *row, 800, rows);
  row->hover(true);
  for (auto const& child : row->children())
    child->hover(true);
  Advance(1000);
  Check(Render(session, *row, 800, rows) != untouched, "hover is visible before recycling");
  items->setCount(1);
  items->arrange({.w = 800, .h = height});
  Check(items->realized(0) == row, "the pooled item is reused");
  Check(Render(session, *row, 800, rows) == untouched, "a reused item starts without hover");
}
}  // namespace

void RecycledRowHoverChecks() {
  UiSession session;
  ItemData data;
  data.identity = 1;
  data.title = L"Song";
  data.subtitle = L"Artist";
  CheckRecycledLooksUntouched(
      session, [] { return std::make_shared<TrackRow>(); },
      [&data](Widget& row) { dynamic_cast<TrackRow&>(row).setData(data, false); }, 56);
  CheckRecycledLooksUntouched(
      session, [] { return std::make_shared<CoverCard>(); },
      [&data](Widget& card) { dynamic_cast<CoverCard&>(card).setData(data); }, 240);
}

void CancelledScrollDragChecks() {
  UiSession session;
  auto const scroll = std::make_shared<ScrollView>();
  scroll->setContent(std::make_shared<Spacer>(0.0f, 1200.0f));
  session.window.setRoot(scroll);
  scroll->arrange({.w = 400, .h = 300});
  Mouse(session.window, WM_LBUTTONDOWN, 395, 10);
  SendMessageW(session.window.hwnd(), WM_MOUSELEAVE, 0, 0);
  Mouse(session.window, WM_MOUSEMOVE, 395, 100);
  float const dragged = scroll->offset();
  Check(dragged > 0, "a mouse drag continues after the pointer leaves the window");
  ReleaseCapture();  // as when Windows takes the pointer away: no button release follows
  Mouse(session.window, WM_MOUSEMOVE, 395, 290);
  Near(scroll->offset(), dragged, .01);
}

void TouchScrollBarChecks() {
  UiSession session;
  auto const scroll = std::make_shared<ScrollView>();
  scroll->setContent(std::make_shared<Spacer>(0.0f, 1200.0f));
  session.window.setRoot(scroll);
  scroll->arrange({.w = 400, .h = 300});
  auto const touch = [&session](PointerEvent::Type type, float y) {
    float const s = session.window.scale();
    session.window.touchEvent(type, {.x = 395 * s, .y = y * s}, false);
  };
  touch(PointerEvent::Down, 10);
  touch(PointerEvent::Move, 100);
  float const dragged = scroll->offset();
  Check(dragged > 0, "a finger drags the scroll bar");
  Mouse(session.window, WM_MOUSEMOVE, 395, 290);  // a cursor left near the bottom
  Near(scroll->offset(), dragged, .01);
  touch(PointerEvent::Move, 60);
  Near(scroll->offset(), 205.48, .01);  // the finger still drags the bar back up
  touch(PointerEvent::Up, 60);
}

void TouchHoverChecks() {
  UiSession session;
  auto const root = std::make_shared<Stack>(true);
  root->cross = Align::Stretch;
  auto const first = std::make_shared<HoverProbe>();
  auto const second = std::make_shared<HoverProbe>();
  first->height = second->height = 50;
  root->add(first);
  root->add(second);
  session.window.setRoot(root);
  root->arrange({.w = 400, .h = 300});
  auto const frame = [&session] { SendMessageW(session.window.hwnd(), WM_SIZE, 0, 0); };
  auto const touch = [&session](PointerEvent::Type type) {
    float const s = session.window.scale();
    session.window.touchEvent(type, {.x = 40 * s, .y = 75 * s}, false);
  };
  Mouse(session.window, WM_MOUSEMOVE, 40, 25);
  Check(first->lit, "the mouse hovers the widget under it");
  touch(PointerEvent::Down);
  touch(PointerEvent::Up);
  frame();
  Check(!first->lit && !second->lit, "a lifted finger leaves nothing hovered");
  Mouse(session.window, WM_MOUSEMOVE, 40, 75);  // Windows echoing the touch position
  frame();
  Check(!second->lit, "an echoed touch position is not a mouse");
  Mouse(session.window, WM_MOUSEMOVE, 60, 25);
  frame();
  Check(first->lit, "a real mouse hovers again");
}

void SeekGlideChecks() {
  UiSession session;
  auto& controller = session.controller;
  controller.hasCur = true;
  controller.audio.load("first.wav", 100, 50, false);
  ++controller.trackSerial;
  auto const seek = std::make_shared<PlaybackSeekSlider>();
  seek->arrange({.w = 400, .h = 24});
  Advance(1000);
  Render(session, *seek, 400, 24);
  Near(seek->displayedValue(), .5, .001);
  Advance(0);
  controller.audio.load("second.wav", 100, 0, false);
  ++controller.trackSerial;
  Render(session, *seek, 400, 24);
  Near(seek->value(), 0, .001);
  Near(seek->displayedValue(), .5, .001);
  Advance(130);
  Check(seek->displayedValue() > 0 && seek->displayedValue() < .5f, "the bar is on its way back");
  Advance(1000);
  Near(seek->displayedValue(), 0, .001);
}

}  // namespace vw::tests
