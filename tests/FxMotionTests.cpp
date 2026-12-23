// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "ui/ExportDialog.h"
#include "ui/FirstFound.h"
#include "ui/Panels.h"
#include "ui/PlaybackMotion.h"
#include "ui/TempoModes.h"
#include "ui/VisualizerTuning.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace vw::tests {
namespace {
using namespace cr;
class Session {
 public:
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;
  Session() : apartment(COINIT_APARTMENTTHREADED) {
    Check(apartment.ok(), "FX apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "FX window");
    Animator::I().setFrameTime(NowMs());
  }
  ~Session() {
    Animator::I().setFrameTime(time);
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  ComApartment apartment;
  Controller controller;
  Window window;
  double const time = FrameTimeMs();
};
Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  return cr::FirstFound(root.children(), [&](auto const& child) { return Named(*child, name); });
}
template <class T>
T* Kind(Widget& root, std::wstring_view name = {}) {
  if (auto* found = dynamic_cast<T*>(&root); found && (name.empty() || root.a11y.name == name))
    return found;
  return cr::FirstFound(root.children(), [&](auto const& child) { return Kind<T>(*child, name); });
}
void Invoke(Widget& root, std::wstring_view name) {
  Animator::I().setFrameTime(NowMs());
  auto* button = Named(root, name);
  Check(button != nullptr && button->invokable(), "named action exists");
  button->invoke();
}
void Layout(Widget& page, float width = 1200, float height = 700) {
  page.measure(Size{.w = width, .h = height});
  page.arrange(Rect{.w = width, .h = height});
}
void Paint(Session& session, Widget& page) {
  Check(session.window.gfx().begin(96), "begin FX frame");
  Painter painter(session.window.gfx().dc(), &session.window.text());
  page.paint(painter);
  Check(SUCCEEDED(painter.dc()->Flush()), "FX frame renders");
  session.window.gfx().end();
}
void Advance(float ms) {
  Animator::I().setFrameTime(NowMs() + ms);
  Animator::I().tick();
}

void ExportPresetAndTimeline() {
  Session session;
  session.controller.user.settings.tempoPresets[2] = {.speed = 1.35f, .pitch = 1.10f};
  Track track;
  track.path = "C:/missing-export-test.wav";
  track.durationSec = 180;
  track.channels = 2;
  track.sampleRate = 48000;
  auto const dialog = std::make_shared<ExportDialog>(track, nullptr);
  session.window.setRoot(dialog);
  Layout(*dialog, 1080, 720);
  auto const* speed = Kind<Slider>(*dialog, L"Speed");
  float const normal = speed->value();
  Invoke(*dialog, L"Rush");
  Advance(130);
  Paint(session, *dialog);
  Check(speed->displayedValue() > normal && speed->displayedValue() < (.85f / 1.5f),
        "export preset animates through intermediate positions");
  Advance(400);
  Paint(session, *dialog);
  Near(speed->value(), .85f / 1.5f, 1e-5);
  Check(!Named(*dialog, L"Reset Speed")->a11y.exposed &&
            !Named(*dialog, L"Reset Pitch")->a11y.exposed,
        "export uses user's saved preset as reset baseline");
  speed->onChange(.7f, true);
  Check(Named(*dialog, L"Reset Speed")->a11y.exposed, "custom departure exposes reset");
  Invoke(*dialog, L"Reset Speed");
  Check(!Named(*dialog, L"Reset Speed")->a11y.exposed, "returning to preset hides reset");
  auto* wave = Kind<ExportWaveform>(*dialog);
  Check((wave != nullptr) && !wave->trimming, "trim is optional and off initially");
  wave->duration = 180;
  wave->start = 0;
  wave->end = 180;
  wave->position = 90;
  wave->setZoom(4);
  Advance(350);
  Paint(session, *dialog);
  double seek = -1;
  wave->seek = [&](double at) { seek = at; };
  wave->pointer(
      {.type = PointerEvent::Down, .pos = {.x = wave->bounds().w / 2, .y = 50}, .button = 1});
  Near(seek, 90, .01);
  wave->pointer({.type = PointerEvent::Move, .pos = {.x = wave->bounds().w * .75f, .y = 50}});
  Near(seek, 101.25, .01);
  wave->pointer({.type = PointerEvent::Up, .button = 1});
  wave->trimming = true;
  double boundary = -1;
  wave->changed = [&](double a, double) { boundary = a; };
  wave->pointer({.type = PointerEvent::Down, .pos = {.x = 1, .y = 60}, .button = 1});
  wave->pointer({.type = PointerEvent::Move, .pos = {.x = wave->bounds().w / 4, .y = 60}});
  Near(boundary, 78.75, .01);
  wave->pointer({.type = PointerEvent::Up, .button = 1});
  auto const* volume = Kind<Slider>(*dialog, L"Preview Volume");
  Check((volume != nullptr) && volume->animateClicks, "preview volume animates clicks");
  Check(Named(*dialog, L"Preview Position") == nullptr, "no duplicated preview timestamp");
  Check(Kind<ScrollView>(*dialog) == nullptr, "export has no scrolling container");
}

void ExportPromptContinuity() {
  Session session;
  session.window.setRoot(std::make_shared<Stack>(true));
  Track track;
  track.path = "C:/missing-export-test.mp3";
  track.format = "MP3";
  track.durationSec = 180;
  track.channels = 2;
  auto const dialog = std::make_shared<ExportDialog>(track, nullptr);
  session.window.showPopup(dialog, {.x = -1, .y = -1}, true);
  Invoke(*dialog, L"Nightcore");
  Invoke(*dialog, L"Close Transformer");
  auto popups = session.window.uiaPopups();
  Check(popups.size() == 2, "unsaved edits open one confirmation");
  auto* prompt = popups.back();
  Check(prompt->dimPreviousPopup && prompt->shareModalBackdrop,
        "confirmation shares backdrop and dims only Transformer");
  Invoke(*prompt, L"Save New Copy");
  SendMessageW(session.window.hwnd(), WM_TIMER, 6, 0);  // drain the normal deferred UI tick
  popups = session.window.uiaPopups();
  Check(popups.size() == 2 && popups.back() == prompt,
        "format choice keeps the same popup and backdrop");
  Check(prompt->a11y.name == L"Save This Copy as FLAC?", "format choice replaces content");
  Invoke(*prompt, L"Cancel");
  SendMessageW(session.window.hwnd(), WM_TIMER, 6, 0);
  popups = session.window.uiaPopups();
  Check(popups.size() == 2 && popups.back() == prompt && prompt->a11y.name == L"Save Your Changes?",
        "cancel returns to unsaved prompt in place");
  Invoke(*prompt, L"Keep Editing");
  Check(session.window.uiaPopups().size() == 1, "keep editing closes only confirmation");
}

void SlidersFollowPresets() {
  Session session;
  session.controller.user.settings.linkSpeedPitch = false;
  auto const page = MakeFxPage();
  session.window.setRoot(page);
  Layout(*page);
  auto const* speed = Kind<Slider>(*page, L"Speed");
  auto const* pitch = Kind<Slider>(*page, L"Pitch");
  Check(speed != nullptr && pitch != nullptr, "FX speed and pitch controls");
  float const start = speed->value();
  Invoke(*page, L"Rush");
  Paint(session, *page);
  Near(speed->displayedValue(), start, 1e-5);
  Advance(130);
  Paint(session, *page);
  float const rush = (Settings::factoryTempo[2].speed - 0.5f) / 1.5f;
  Check(speed->displayedValue() > start && speed->displayedValue() < rush,
        "speed moves through intermediate values");
  Check(pitch->displayedValue() > 0.5f && pitch->displayedValue() < 0.55f,
        "pitch moves with speed");
  Advance(300);
  Paint(session, *page);
  Near(speed->value(), rush, 1e-5);
  Check(!Named(*page, L"Reset Speed")->a11y.exposed && !Named(*page, L"Reset Pitch")->a11y.exposed,
        "selected saved preset is the reset baseline");
  speed->onChange(0.6f, true);
  Check(Named(*page, L"Reset Speed")->a11y.exposed, "manual departure exposes reset");
  Invoke(*page, L"Reset Speed");
  Advance(400);
  Paint(session, *page);
  Near(speed->value(), rush, 1e-5);
  Check(!Named(*page, L"Reset Speed")->a11y.exposed, "reset disappears when back at default");
  Animator::I().setFrameTime(NowMs());
  ApplyTempoPreset(0);
  page->tick();
  Advance(130);
  Paint(session, *page);
  Check(speed->displayedValue() < rush && speed->displayedValue() > (0.85f - 0.5f) / 1.5f,
        "external player shortcuts animate the FX slider");
  speed->onChange(0.5f, true);
  Near(speed->value(), 0.5, 1e-5);
  Near(session.controller.audio.speed(), 1.25, 1e-5);
}
void PresetEditorAndPlayers() {
  Session session;
  auto const page = MakeFxPage();
  session.window.setRoot(page);
  Layout(*page);
  ApplyTempoPreset(0);
  Invoke(*page, L"Edit Playback Presets");
  auto popups = session.window.uiaPopups();
  Check(popups.size() == 1, "preset editor opens one card");
  auto const* speed = Kind<Slider>(*popups[0], L"Preset Speed");
  Check(speed != nullptr, "editable preset speed");
  speed->onChange(0.6f, true);
  Invoke(*popups[0], L"Save Presets");
  Near(TempoPresetAt(0).speed, 1.4, 1e-5);
  Near(session.controller.audio.speed(), 1.4, 1e-5);
  page->tick();
  Check(!Named(*page, L"Reset Speed")->a11y.exposed && !Named(*page, L"Reset Pitch")->a11y.exposed,
        "saved custom preset becomes the FX reset baseline");
  auto const quick = MakeTempoButton(false, 40);
  SyncTempoButton(*quick);
  quick->invoke();
  Near(session.controller.audio.speed(), 1, 1e-5);
  quick->invoke();
  Near(session.controller.audio.speed(), 1.4, 1e-5);
  ShowTempoPresetEditor();
  popups = session.window.uiaPopups();
  Check(popups.size() == 1, "editor reopens");
  Check(Named(*popups[0], L"Restore Factory Defaults") == nullptr, "no redundant footer reset");
  Check(Named(*popups[0], L"Cancel") == nullptr, "close icon replaces footer cancel");
  Invoke(*popups[0], L"Reset Preset Speed");
  Invoke(*popups[0], L"Save Presets");
  Check(session.controller.user.settings.tempoPresets == Settings::factoryTempo,
        "individual reset restores the edited preset");
  Near(session.controller.audio.speed(), 0.85, 1e-5);
  ShowTempoPresetEditor();
  popups = session.window.uiaPopups();
  auto* editor = popups[0];
  Layout(*editor, 560, 650);
  Check(editor->measure({.w = 1200, .h = 700}).h < 370, "editor reclaims footer space");
  speed = Kind<Slider>(*editor, L"Preset Speed");
  speed->onChange(0.28f, true);
  Invoke(*editor, L"Close");
  popups = session.window.uiaPopups();
  Check(popups.size() == 2, "modified draft requires discard confirmation");
  Check(popups.back()->shareModalBackdrop && popups.back()->dimPreviousPopup,
        "discard confirmation dims only its parent card");
  Invoke(*popups.back(), L"Keep Editing");
  Check(session.window.uiaPopups().size() == 1, "keep editing retains draft");
  Invoke(*editor, L"Save Presets");
  Near(TempoPresetAt(0).speed, 0.9, 1e-5);
  ShowTempoPresetEditor();
  popups = session.window.uiaPopups();
  auto const* pitch = Kind<Slider>(*popups[0], L"Preset Pitch");
  pitch->onChange(0.477f, true);
  Check(popups[0]->captureKey(KeyEvent{.vk = VK_ESCAPE}), "escape uses guarded close");
  popups = session.window.uiaPopups();
  Check(popups.size() == 2, "escape confirms unsaved changes");
  Invoke(*popups.back(), L"Discard");
  Near(TempoPresetAt(0).pitch, 0.85, 1e-5);
  ApplyTempoPreset(-1);
  Near(session.controller.audio.speed(), 1, 1e-5);
  Near(session.controller.audio.pitch(), 1, 1e-5);
}
void ExpandedVisualizerPersists() {
  Session session;
  auto const page = MakeFxPage();
  session.window.setRoot(page);
  Layout(*page);
  auto const* spectrum = Kind<Spectrum>(*page);
  Check(spectrum != nullptr, "FX spectrum");
  float const normalHeight = spectrum->bounds().h;
  Invoke(*page, L"Expand visualizer");
  Advance(160);
  Layout(*page);
  Check(spectrum->bounds().h > normalHeight && spectrum->bounds().h < 650,
        "visualizer expands through intermediate bounds");
  Advance(400);
  Layout(*page);
  Paint(session, *page);
  Check(spectrum->bounds().h > 600, "visualizer fills the available content height");
  auto const restored = MakeFxPage();
  session.window.setRoot(restored);
  Layout(*restored);
  auto const* reopened = Kind<Spectrum>(*restored);
  Check(reopened != nullptr && reopened->bounds().h > 600, "returning to FX retains expanded mode");
  int const bars = reopened->barCount();
  Layout(*restored, 2200);
  Check(reopened->barCount() > bars, "wide visualizer adds bars");
  Layout(*restored, 700);
  Check(reopened->barCount() < bars, "narrow visualizer reduces bars");
  Paint(session, *restored);
  Invoke(*restored, L"Restore FX Studio");
  Advance(400);
  Layout(*restored);
  Check(!session.controller.user.settings.fxVisualizerExpanded,
        "restore clears the expanded preference");
  Check(Named(*restored, L"Edit Playback Presets")->parent()->parent()->visible,
        "tempo controls return after restoring FX");
}
void ProductionVisualizerControls() {
  Session session;
  session.controller.user.settings.visualizer.enabled = true;
  auto const panel = MakeVisualizerTuningPanel();
  session.window.setRoot(panel);
  PresentVisualizerTuner(*panel, true);
  Advance(300);
  Layout(*panel, 212, 700);
  CompareVisualizerControls(session.window, *panel);
}
void SharedVisualizerBars() {
  Session session;
  auto const page = MakeFxPage();
  session.window.setRoot(page);
  for (float const width : {700.0f, 1200.0f, 2200.0f}) {
    session.controller.user.settings.fxVisualizerExpanded = false;
    Layout(*page, width);
    Paint(session, *page);
    auto const* spectrum = Kind<Spectrum>(*page);
    Check(spectrum != nullptr, "production spectrum exists");
    int const expected = spectrum->barCount();
    Invoke(*page, L"Expand visualizer");
    Advance(160);
    Layout(*page, width);
    Paint(session, *page);
    Check(spectrum->barCount() == expected, "same bar count throughout expansion");
    Advance(400);
    Layout(*page, width);
    Paint(session, *page);
    Check(spectrum->barCount() == expected, "expanded view reads preview count directly");
    auto const expanded = spectrum->bounds().h;
    Invoke(*page, L"Restore FX Studio");
    Advance(400);
    Layout(*page, width);
    Check(spectrum->barCount() == expected && spectrum->bounds().h < expanded,
          "collapse changes geometry while retaining count");
  }
  for (auto const profile : {VisualizerMode::Resonance, VisualizerMode::Alternative}) {
    LiveVisualizerMode() = profile;
    LiveVisualizerPreset().bars = 1.5f;
    SetVisualizerPreviewWidth(1232);
    Spectrum spectrum;
    spectrum.arrange({.w = 2000, .h = 700});
    Check(spectrum.barCount() == VisualizerBarCount(1232, 1.5f),
          "each profile uses calibrated preview width even when full screen opens first");
  }
}

void PlaybackSliderClicks() {
  Session session;
  auto slider = std::make_shared<Slider>();
  session.window.setRoot(slider);
  Layout(*slider, 200, 24);
  slider->animateClicks = true;
  slider->setValue(0.15f);
  float applied = -1;
  bool final = false;
  slider->onChange = [&](float v, bool done) {
    applied = v;
    final = done;
  };
  double const now = FrameTimeMs();
  auto const point = [&](PointerEvent::Type type, float x) {
    slider->pointer({.type = type, .pos = {.x = x, .y = 12}, .button = 1});
  };
  point(PointerEvent::Down, 160);
  Near(applied, 0.8, 1e-5);
  Near(slider->displayedValue(), 0.15, 1e-5);
  Check(!final, "click starts display motion without delaying the value callback");
  point(PointerEvent::Up, 160);
  Check(final, "release immediately commits the seek destination");
  // New animations start on the real monotonic clock. Do not start a second click
  // while the test frame clock is artificially ahead of that clock.
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  Animator::I().setFrameTime(NowMs());
  float const middle = slider->displayedValue();
  Check(middle > 0.15f && middle < 0.8f, "click moves through intermediate positions");
  slider->setValue(0.802f);
  Check(slider->displayedValue() < 0.8f, "playback polling preserves click motion");
  point(PointerEvent::Down, 40);
  Near(slider->displayedValue(), middle + 0.002, 1e-5);
  point(PointerEvent::Move, 60);
  Near(slider->displayedValue(), 0.3, 1e-5);
  point(PointerEvent::Move, 40);
  Near(slider->displayedValue(), 0.2, 1e-5);
  point(PointerEvent::Up, 40);
  Animator::I().setFrameTime(now + 200);
  Near(slider->displayedValue(), 0.2, 1e-5);
  Animator::I().setFrameTime(NowMs());
  point(PointerEvent::Down, 160);
  point(PointerEvent::Up, 160);
  Animator::I().setFrameTime(now + 340);
  Near(slider->displayedValue(), 0.8, 1e-5);
  slider->animateClicks = false;
  point(PointerEvent::Down, 20);
  Near(slider->displayedValue(), 0.1, 1e-5);
  point(PointerEvent::Up, 20);
  Check(final, "other sliders retain their immediate interaction");
}

void PlaybackPresentation() {
  PlaybackPosition clock;
  Near(clock.sample(10, 200, 1, true, 1, 0, 0), 10, 1e-6);
  double previous = 10;
  for (int frame = 1; frame <= 120; ++frame) {
    double const now = frame * 1000.0 / 60;
    double const actual = 10 + std::floor(now / 40) * 0.04;
    double const shown = clock.sample(actual, 200, 1, true, 1, 0, now);
    Check(shown > previous && shown - previous < 0.025,
          "seek display advances each frame between coarse callback positions");
    Check(std::abs(shown - actual) < 0.08, "presentation stays anchored to audio");
    previous = shown;
  }
  Near(clock.sample(12.01, 200, 1, true, 1, 1, 2010), 12.01, 1e-6);
  Near(clock.sample(12.01, 200, 1, false, 1, 1, 2020), 12.01, 1e-6);
  Near(clock.sample(12.01, 200, 1, false, 1, 1, 2100), 12.01, 1e-6);
  Near(clock.sample(0, 20, 1, true, 2, 1, 2110), 0, 1e-6);
  clock.sample(0, 20, 1, true, 2, 1, 2200);
  Near(clock.sample(0, 20, 1, true, 2, 1, 2300), 0, 1e-6);
  Check(PlaybackFxHeight(0.05f) < 0.2f && PlaybackFxHeight(0.2f) > 0.35f &&
            PlaybackFxHeight(0.6f) > 0.7f && PlaybackFxHeight(1) < 0.97f,
        "icon-only response uses more height while preserving quiet detail and headroom");
  for (auto const kind : {ColorKind::Default, ColorKind::NeonPink, ColorKind::Custom}) {
    auto const dark = BuildPalette(true, kind, Rgb(0xD93A3A));
    Check(dark.bg.r == 0 && dark.bg.g == 0 && dark.bg.b == 0 && dark.surface.r == 0 &&
              dark.container.r > 0,
          "all dark accents use black with raised gray panels");
    Check(BuildPalette(false, kind, Rgb(0xD93A3A)).bg.r > 0.5f,
          "light appearance retains its light surface");
  }
}

}  // namespace
std::span<const Case> FxMotionCases() {
  static const Case cases[] = {
      {.name = "background-export-progress", .run = BackgroundExportUiChecks},
      {.name = "stepped-controls-animate", .run = SteppedControlAnimationChecks},
      {.name = "number-sign-fixed-position", .run = NumberSignAnimationChecks},
      {.name = "export-presets-and-timeline", .run = ExportPresetAndTimeline},
      {.name = "export-prompt-continuity", .run = ExportPromptContinuity},
      {.name = "playback-slider-clicks", .run = PlaybackSliderClicks},
      {.name = "playback-presentation", .run = PlaybackPresentation},
      {.name = "fx-sliders-follow-presets", .run = SlidersFollowPresets},
      {.name = "fx-edit-presets-and-player-sync", .run = PresetEditorAndPlayers},
      {.name = "fx-expanded-visualizer-persistence", .run = ExpandedVisualizerPersists},
      {.name = "fx-production-visualizer-tuning", .run = ProductionVisualizerControls},
      {.name = "fx-shared-visualizer-bars", .run = SharedVisualizerBars}};
  return cases;
}
}  // namespace vw::tests
