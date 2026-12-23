// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "UiTestSupport.h"
#include "core/App.h"
#include "ui/FirstFound.h"
#include "ui/NowPlayingRows.h"
#include "ui/PanelDestination.h"
#include "ui/Panels.h"
#include "ui/SearchHistory.h"
#include "ui/SearchTitle.h"
#include "ui/TrackSortControls.h"
#include "ui/TransitionPane.h"
#include "ui/VisualizerTuning.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace vw::tests {
namespace {
using namespace cr;
using Session = UiSession;

}  // namespace

void SearchHistoryMotionChecks() {
  Session session;
  auto const history = std::make_shared<SearchHistory>();
  session.window.setRoot(history);
  history->refresh({"One", "Two", "Three", "Four"});
  Check(history->children().size() == 4, "heading and only three recent searches");
  auto const size = history->desired({.w = 400, .h = 500});
  history->arrange({.w = 400, .h = size.h});
  UINT const height = static_cast<UINT>(std::ceil(size.h));
  history->setOpen(true);
  double const opening = NowMs();
  Animator::I().setFrameTime(opening + 30);
  auto const first = Render(session, *history, 400, height);
  Animator::I().setFrameTime(opening + 90);
  auto const middle = Render(session, *history, 400, height);
  Animator::I().setFrameTime(opening + 300);
  auto const complete = Render(session, *history, 400, height);
  auto const bottom = [height](auto const& pixels) {
    int last = -1;
    for (UINT y = 0; y < height; ++y)
      if (pixels[(static_cast<size_t>(y) * 400 + 200) * 4 + 3]) last = static_cast<int>(y);
    return last;
  };
  Check(bottom(first) < bottom(middle) && bottom(middle) <= bottom(complete),
        "history unfolds spatially over several frames");
  Check(first[(10 * 400 + 200) * 4 + 3] == complete[(10 * 400 + 200) * 4 + 3],
        "revealed history surface stays opaque rather than fading");
  Check(history->hitTest({.x = 20, .y = 45}) != nullptr, "open history accepts input");
  history->setOpen(false);
  Check(history->hitTest({.x = 20, .y = 45}) == nullptr, "closing history cannot intercept clicks");
  Animator::I().setFrameTime(NowMs() + 100);
  Check(Render(session, *history, 400, height) != complete, "closing retracts progressively");
  history->setOpen(true);
  Animator::I().setFrameTime(NowMs() + 300);
  Render(session, *history, 400, height);
  Check(history->visible, "reopening during close finishes open");
  history->setOpen(false);
  Animator::I().setFrameTime(NowMs() + 300);
  Render(session, *history, 400, height);
  Check(!history->visible && !history->a11y.exposed, "completed close hides the history");
}

void HeartMotionChecks() {
  Session session;
  for (float const size : {22.0f, 28.0f}) {
    auto const heart = std::make_shared<IconButton>(L"", size, 46.0f, [] {});
    session.window.setRoot(heart);
    heart->arrange({.w = 46, .h = 46});
    heart->setHeartState(false, false);
    auto const outline = Render(session, *heart, 46, 46);
    heart->setHeartState(true, true);
    double const start = NowMs();
    Animator::I().setFrameTime(start + 130);
    auto const filling = Render(session, *heart, 46, 46);
    Animator::I().setFrameTime(start + 260);
    auto const burst = Render(session, *heart, 64, 64);
    for (size_t y = 0; y < 64; ++y)
      for (size_t x = 0; x < 64; ++x)
        if (x >= 46 || y >= 46)
          Check(burst[(y * 64 + x) * 4 + 3] == 0, "heart effects stay within the button");
    Animator::I().setFrameTime(start + 800);
    Animator::I().tick();
    auto const filled = Render(session, *heart, 46, 46);
    Check(filling != filled && filled != outline, "heart fills and settles at both player sizes");
    heart->setHeartState(false, true);
    Animator::I().setFrameTime(NowMs() + 90);
    Check(Render(session, *heart, 46, 46) != outline, "unfavourite animates back to its outline");
    heart->setHeartState(true, true);
    Animator::I().setFrameTime(NowMs() + 800);
    Animator::I().tick();
    Check(Render(session, *heart, 46, 46) == filled,
          "interrupted heart motion reaches correct state");
    Near(heart->bounds().w, 46, 0);
  }
}

void LiveQueueColourChecks() {
  Session session;
  auto const row = std::make_shared<now_playing_detail::QueueRow>();
  session.window.setRoot(row);
  session.controller.hasCur = true;
  session.controller.queue.setQueue({1, 2}, 0);
  Track track;
  track.title = "A sustained title";
  row->setData(0, &track, true);
  row->arrange({.w = 400, .h = 58});
  auto& accent = now_playing_detail::Accent();
  accent = Rgb(0xED4545);
  auto const red = Render(session, *row, 400, 58);
  accent = Rgb(0x4585ED);
  auto const blue = Render(session, *row, 400, 58);
  Check(red != blue, "current queue title follows a new accent without rebinding");
  Check(session.controller.queue.jumpTo(1), "advance current queue position");
  auto const inactive = Render(session, *row, 400, 58);
  Check(inactive != blue, "previous playing row immediately loses its highlight");
  accent = Rgb(0x45ED85);
  Check(Render(session, *row, 400, 58) == inactive, "inactive title stays neutral");
  accent = Color{.r = -1};
}

void VisualizerColourChecks() {
  Session session;
  Check(session.controller.user.settings.visualizerGradients, "gradient defaults on");
  for (bool const dark : {false, true}) {
    SetPalette(BuildPalette(dark, ColorKind::Default, Rgb(0x4C7DD9)));
    for (auto const mode : {VisualizerMode::Resonance, VisualizerMode::Alternative}) {
      LiveVisualizerMode() = mode;
      auto const spectrum = std::make_shared<Spectrum>();
      session.window.setRoot(spectrum);
      SetVisualizerPreviewWidth(640);
      spectrum->arrange({.w = 640, .h = 200});
      session.controller.user.settings.visualizerGradients = true;
      auto const gradient = Render(session, *spectrum, 640, 200);
      session.controller.user.settings.visualizerGradients = false;
      auto const mono = Render(session, *spectrum, 640, 200);
      Check(gradient != mono, "both profiles support gradient and theme-colour rendering");
      for (size_t i = 3; i < mono.size(); i += 4)
        Check(mono[i] == gradient[i], "colour preference does not change bar geometry or opacity");
      Check(Render(session, *spectrum, 640, 200) == mono, "theme shading stays stable");
    }
  }
}

void SortPillMotionChecks() {
  Session session;
  SetPalette(BuildPalette(true, ColorKind::Default, {}));
  auto const pill = std::make_shared<TrackSortButton>([] {}, true);
  session.window.setRoot(pill);
  pill->setOrder(L"A to Z", true);
  float const narrow = pill->measure({.w = 500, .h = 40}).w;
  pill->arrange({.w = narrow, .h = 40});
  pill->setOrder(L"Newest First", false);
  double const start = NowMs();
  Animator::I().setFrameTime(start + 70);
  float const during = pill->measure({.w = 500, .h = 40}).w;
  pill->arrange({.w = during, .h = 40});
  auto const middle = Render(session, *pill, 200, 40);
  Animator::I().setFrameTime(start + 300);
  float const wide = pill->measure({.w = 500, .h = 40}).w;
  Check(narrow < during && during < wide, "direction pill grows progressively");
  pill->arrange({.w = wide, .h = 40});
  Check(middle != Render(session, *pill, 200, 40), "label and vector direction animate");
  Check(pill->a11y.name == L"Newest First", "sort state updates immediately");
  Animator::I().tick();
  pill->setOrder(L"Z to A", false);
  Animator::I().setFrameTime(NowMs() + 80);
  float const shrinking = pill->measure({.w = 500, .h = 40}).w;
  Check(shrinking < wide && shrinking > narrow, "direction pill shrinks progressively");
  auto const selector = std::make_shared<TrackSortButton>([] {}, false);
  session.window.setRoot(selector);
  selector->setOrder(L"Name", true);
  float const nameWidth = selector->measure({.w = 500, .h = 40}).w;
  selector->setOrder(L"Songs", true);
  double const selectorStart = NowMs();
  Animator::I().setFrameTime(selectorStart + 80);
  float const intermediate = selector->measure({.w = 500, .h = 40}).w;
  Animator::I().setFrameTime(selectorStart + 300);
  float const songsWidth = selector->measure({.w = 500, .h = 40}).w;
  Check(nameWidth < intermediate && intermediate < songsWidth,
        "sort selector width follows its label progressively");
  selector->setOrder(L"Name", true);
  Animator::I().setFrameTime(NowMs() + 80);
  Check(selector->measure({.w = 500, .h = 40}).w > nameWidth &&
            selector->measure({.w = 500, .h = 40}).w < songsWidth,
        "sort selector also shrinks progressively");
  for (auto const* label : {L"A to Z", L"Z to A", L"Shortest First", L"Longest First",
                            L"Oldest First", L"Newest First"}) {
    pill->setOrder(label, true);
    Animator::I().setFrameTime(NowMs() + 300);
    UINT const width = static_cast<UINT>(std::ceil(pill->measure({.w = 500, .h = 40}).w));
    pill->arrange({.w = static_cast<float>(width), .h = 40});
    auto const pixels = Render(session, *pill, width, 40);
    UINT left = width, right = 0, top = 40, bottom = 0;
    for (UINT y = 2; y < 38; ++y)
      for (UINT x = 8; x + 8 < width; ++x) {
        size_t const offset = static_cast<size_t>(y * width + x) * 4;
        if (pixels[offset] > 130 && pixels[offset + 1] > 130 && pixels[offset + 2] > 130) {
          left = std::min(left, x);
          right = std::max(right, x);
          top = std::min(top, y);
          bottom = std::max(bottom, y);
        }
      }
    Check(
        left < right && std::abs(static_cast<int>(left) - static_cast<int>(width - 1 - right)) <= 8,
        "sort direction icon and label have balanced visible margins");
    Check(top < bottom && bottom - top <= 18, "all sort direction labels stay on one line");
  }
}

void CardPressChecks() {
  Session session;
  for (int kind = 0; kind < 3; ++kind) {
    int invoked = 0;
    std::shared_ptr<Widget> card;
    if (kind == 0) {
      auto const panel = std::make_shared<ClickPanel>();
      panel->onClick = [&] { ++invoked; };
      card = panel;
    } else if (kind == 1) {
      auto const cover = std::make_shared<CoverCard>();
      cover->onClick = [&] { ++invoked; };
      card = cover;
    } else {
      auto const row = std::make_shared<TrackRow>();
      row->onClick = [&] { ++invoked; };
      card = row;
    }
    session.window.setRoot(card);
    card->arrange({.w = 300, .h = 200});
    auto const rest = Render(session, *card, 300, 200);
    card->pointer({.type = PointerEvent::Down, .pos = {.x = 20, .y = 20}, .button = 1});
    Animator::I().setFrameTime(NowMs() + 100);
    auto const pressed = Render(session, *card, 300, 200);
    Check(rest == pressed, "holding a card adds no pressed highlight");
    Animator::I().setFrameTime(NowMs() + 160);
    Check(pressed == Render(session, *card, 300, 200), "holding remains visually stable");
    card->pointer({.type = PointerEvent::Up, .pos = {.x = 350, .y = 20}, .button = 1});
    Check(invoked == 0, "release outside cancels the action");
    Animator::I().setFrameTime(NowMs() + 100);
    Animator::I().tick();
    Check(rest == Render(session, *card, 300, 200),
          "press releases within 100ms without lingering brightness");
    card->pointer({.type = PointerEvent::Down, .pos = {.x = 20, .y = 20}, .button = 1});
    card->pointer({.type = PointerEvent::Up, .pos = {.x = 20, .y = 20}, .button = 1});
    Check(invoked == 1, "a completed press invokes once");
  }
}

void TrackCurrentMotionChecks() {
  Session session;
  auto const row = std::make_shared<TrackRow>();
  session.window.setRoot(row);
  ItemData data;
  data.identity = 101;
  data.title = L"Animated playing track";
  data.subtitle = L"Artist";
  row->setData(data, false);
  row->setCurrent(false);
  row->arrange({.w = 700, .h = 56});
  auto const rest = Render(session, *row, 700, 56);
  row->setCurrent(true);
  double const start = NowMs();
  Animator::I().setFrameTime(start + 70);
  auto const entering = Render(session, *row, 700, 56);
  // Rebinding the same track must not restart its playing-state transition.
  row->setData(data, false);
  row->setCurrent(true);
  Animator::I().setFrameTime(start + 300);
  Animator::I().tick();
  auto const active = Render(session, *row, 700, 56);
  Check(rest != entering && entering != active, "playing row passes through intermediate colours");
  auto const changed = [&](size_t x, size_t y) {
    size_t const pixel = (y * 700 + x) * 4;
    return rest[pixel + 3] != entering[pixel + 3] && entering[pixel + 3] != active[pixel + 3];
  };
  Check(changed(600, 28), "playing background animates independently of text ink");
  size_t titleChanges = 0;
  for (size_t y = 8; y < 28; ++y)
    for (size_t x = 64; x < 250; ++x) {
      size_t const pixel = (y * 700 + x) * 4;
      if (rest[pixel] != entering[pixel] && entering[pixel] != active[pixel]) ++titleChanges;
    }
  Check(titleChanges > 20, "playing title colour animates with the row surface");
  row->setCurrent(false);
  Animator::I().setFrameTime(NowMs() + 70);
  auto const leaving = Render(session, *row, 700, 56);
  Check(leaving != active && leaving != rest, "previous playing row eases back to neutral");
  row->setCurrent(true);
  Animator::I().setFrameTime(NowMs() + 300);
  Animator::I().tick();
  Check(Render(session, *row, 700, 56) == active,
        "rapid playing-state reversal reaches its target");
  data.identity = 102;
  row->setData(data, false);
  row->setCurrent(false);
  Check(Render(session, *row, 700, 56) == rest,
        "recycled row does not inherit playing-state motion");
}

void SearchTitleMotionChecks() {
  Session session;
  TextStyle style;
  style.size = 28;
  auto const title = std::make_shared<SearchTitle>(L"Results for \"2\"", style);
  session.window.setRoot(title);
  title->arrange({.w = 700, .h = 45});
  title->setQuery(L"Results for \"22\"");
  Check(title->text() == L"Results for \"22\"", "query updates before its presentation finishes");
  double const start = NowMs();
  Animator::I().setFrameTime(start);
  auto const before = Render(session, *title, 700, 45);
  Animator::I().setFrameTime(start + 25);
  auto const early = Render(session, *title, 700, 45);
  Animator::I().setFrameTime(start + 180);
  auto const after = Render(session, *title, 700, 45);
  Check(early != after, "changed query glyphs reveal progressively");
  // Away from the one clipping edge, a wipe shows complete old or new glyph pixels,
  // never a shifted or faded copy of either image.
  size_t mixedPixels = 0;
  for (size_t i = 0; i < early.size(); i += 4) {
    bool sameBefore = true, sameAfter = true;
    for (size_t c = 0; c < 4; ++c) {
      sameBefore &= early[i + c] == before[i + c];
      sameAfter &= early[i + c] == after[i + c];
    }
    if (!sameBefore && !sameAfter) ++mixedPixels;
  }
  Check(mixedPixels <= 90,
        "wipe preserves stationary opaque glyphs outside its narrow reveal edge");
  title->setQuery(L"Results for \"2\"");
  Animator::I().setFrameTime(NowMs() + 25);
  auto const deleting = Render(session, *title, 700, 45);
  Animator::I().setFrameTime(NowMs() + 180);
  Check(deleting != Render(session, *title, 700, 45), "query deletion animates");
}

void QueueEntryMotionChecks() {
  Session session;
  auto const view = std::make_shared<NowPlayingView>();
  session.window.setRoot(view);
  auto const findName = [](auto&& self, Widget& root, std::wstring_view name) -> Widget* {
    if (root.a11y.name == name) return &root;
    return cr::FirstFound(root.children(),
                          [&](auto const& child) { return self(self, *child, name); });
  };
  std::vector<TrackId> ids;
  for (TrackId id = 1; id <= 60; ++id)
    ids.push_back(id);
  auto& controller = session.controller;
  controller.queue.setQueue(ids, 0);
  controller.hasCur = true;
  controller.cur.id = 1;
  controller.cur.title = "Queue fixture";
  controller.user.settings.artColors = false;
  view->arrange({.w = 1400, .h = 800});
  view->tick();
  view->openPanel(0);
  view->arrange({.w = 1400, .h = 800});
  Animator::I().setFrameTime(NowMs() + 50);
  view->tick();
  Check(view->openness() > 0.001f, "opened player processes live lyric updates");
  auto const find = [](auto&& self, Widget& widget) -> ScrollView* {
    if (auto* scroll = dynamic_cast<ScrollView*>(&widget))
      if (std::ranges::any_of(scroll->children(), [](auto const& child) {
            return dynamic_cast<VirtualItems*>(child.get()) != nullptr;
          }))
        return scroll;
    return cr::FirstFound(widget.children(), [&](auto const& child) { return self(self, *child); });
  };
  Check(findName(findName, *view, L"Back to Queue") == nullptr, "queue has no redundant queue tab");
  auto* lyricsLink = findName(findName, *view, L"Lyrics");
  Check(lyricsLink != nullptr, "lyrics destination is discoverable");
  // The contextual destination is hidden when no lyrics exist.
  auto* destination = dynamic_cast<PanelDestination*>(lyricsLink);
  if (destination == nullptr) {
    auto const findDestination = [](auto&& self, Widget& root) -> PanelDestination* {
      if (auto* result = dynamic_cast<PanelDestination*>(&root)) return result;
      return cr::FirstFound(root.children(), [&](auto const& child) { return self(self, *child); });
    };
    destination = findDestination(findDestination, *view);
  }
  Check((destination != nullptr) && !destination->a11y.exposed,
        "no-lyrics queue omits the contextual link");
  controller.lyrics.has = true;
  controller.lyrics.synced = false;
  controller.lyrics.plain = "Fixture lyric";
  view->tick();
  Check(destination->a11y.exposed && destination->a11y.name == L"Lyrics",
        "available lyrics expose their destination");
  destination->invoke();
  Check(destination->a11y.name == L"Back to Queue", "lyrics offers a clear return destination");
  destination->invoke();
  Check(destination->a11y.name == L"Lyrics",
        "return restores queue content and lyrics destination");
  auto* scroll = find(find, *view);
  Check(scroll != nullptr, "queue viewport is available before entry animation");
  float const entryX = scroll->parent()->bounds().x;
  Animator::I().setFrameTime(NowMs() + 400);
  Render(session, *view, 1400, 800);
  Near(scroll->parent()->bounds().x, entryX, 0.01);
  scroll->scrollTo(500, false);
  Check(controller.queue.jumpTo(30), "advance far enough to require queue scrolling");
  controller.cur.id = 31;
  ++controller.trackSerial;
  ++controller.queueSerial;
  view->tick();
  Near(scroll->offset(), 500, 0.01);
  Check(scroll->moving(), "track change retargets queue scroll instead of jumping");
  Animator::I().setFrameTime(NowMs() + 30);
  Render(session, *view, 1400, 800);
  Check(scroll->offset() > 500 && scroll->offset() < 29 * 58,
        "queue scroll passes through an intermediate position");
}

void AccentRoleMotionChecks() {
  Session session;
  auto const button = std::make_shared<IconButton>(L"", 24.0f, 44.0f, [] {}, true);
  button->enableMorph(false);
  button->arrange({.w = 44, .h = 44});
  session.window.setRoot(button);
  for (auto const pair :
       {std::pair{Rgb(0xF02020), Rgb(0x2040F0)}, std::pair{Rgb(0x999999), Rgb(0xE6D32A)}}) {
    auto const a = AccentRolesFor(pair.first), b = AccentRolesFor(pair.second);
    auto previous = a;
    button->setTintRoles(a);
    auto pixels = Render(session, *button, 44, 44);
    int visibleChanges = 0;
    for (int frame = 1; frame <= 30; ++frame) {
      auto const roles = MixAccentRoles(a, b, static_cast<float>(frame) / 30);
      for (auto const component :
           {std::pair{roles.ink.r, previous.ink.r}, std::pair{roles.ink.g, previous.ink.g},
            std::pair{roles.ink.b, previous.ink.b}})
        Check(std::abs(component.first - component.second) < 0.035f,
              "colour motion has no contrast-threshold jump, including grey covers");
      button->setTintRoles(roles);
      auto next = Render(session, *button, 44, 44);
      if (next != pixels) ++visibleChanges;
      pixels = std::move(next);
      previous = roles;
    }
    Check(visibleChanges >= 27,
          "finished control colours change at frame cadence without plateaus");
  }
}

}  // namespace vw::tests
