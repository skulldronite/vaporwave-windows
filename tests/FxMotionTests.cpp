#include "TestSupport.h"
#include "core/App.h"
#include "ui/Panels.h"
#include "ui/ExportDialog.h"
#include "ui/PlaybackMotion.h"
#include "ui/TempoModes.h"
#include "ui/VisualizerTuning.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <cmath>

namespace vw::tests {
void BackgroundExportUiChecks();
void CompareVisualizerControls(cr::Window&, cr::Widget&);
namespace {
using namespace cr;
class Session {
 public:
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
    if (IsWindow(window.hwnd())) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  ComApartment apartment;
  Controller controller;
  Window window;
  double const time = FrameTimeMs();
};
Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  for (auto const& child : root.children())
    if (auto* found = Named(*child, name)) return found;
  return nullptr;
}
template <class T>
T* Kind(Widget& root, std::wstring_view name = {}) {
  if (auto* found = dynamic_cast<T*>(&root); found && (name.empty() || root.a11y.name == name))
    return found;
  for (auto const& child : root.children())
    if (auto* found = Kind<T>(*child, name)) return found;
  return nullptr;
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
  track.durationSec = 180; track.channels = 2; track.sampleRate = 48000;
  auto dialog = std::make_shared<ExportDialog>(track, nullptr);
  session.window.setRoot(dialog);
  Layout(*dialog, 1080, 720);
  auto* speed = Kind<Slider>(*dialog, L"Speed");
  float const normal = speed->value();
  Invoke(*dialog, L"Rush");
  Advance(130); Paint(session, *dialog);
  Check(speed->displayedValue() > normal && speed->displayedValue() < (.85f / 1.5f),
        "export preset animates through intermediate positions");
  Advance(400); Paint(session, *dialog);
  Near(speed->value(), .85f / 1.5f, 1e-5);
  Check(!Named(*dialog, L"Reset Speed")->a11y.exposed &&
        !Named(*dialog, L"Reset Pitch")->a11y.exposed,
        "export uses user's saved preset as reset baseline");
  speed->onChange(.7f, true);
  Check(Named(*dialog, L"Reset Speed")->a11y.exposed, "custom departure exposes reset");
  Invoke(*dialog, L"Reset Speed");
  Check(!Named(*dialog, L"Reset Speed")->a11y.exposed, "returning to preset hides reset");
  auto* wave = Kind<ExportWaveform>(*dialog);
  Check(wave && !wave->trimming, "trim is optional and off initially");
  wave->duration = 180; wave->start = 0; wave->end = 180;
  wave->position = 90; wave->setZoom(4);
  Advance(350); Paint(session, *dialog);
  double seek = -1;
  wave->seek = [&](double at) { seek = at; };
  wave->pointer({.type = PointerEvent::Down,
                 .pos = {.x = wave->bounds().w / 2, .y = 50}, .button = 1});
  Near(seek, 90, .01);
  wave->pointer({.type = PointerEvent::Move,
                 .pos = {.x = wave->bounds().w * .75f, .y = 50}});
  Near(seek, 101.25, .01);
  wave->pointer({.type = PointerEvent::Up, .button = 1});
  wave->trimming = true;
  double boundary = -1;
  wave->changed = [&](double a, double) { boundary = a; };
  wave->pointer({.type = PointerEvent::Down, .pos = {.x = 1, .y = 60}, .button = 1});
  wave->pointer({.type = PointerEvent::Move,
                 .pos = {.x = wave->bounds().w / 4, .y = 60}});
  Near(boundary, 78.75, .01);
  wave->pointer({.type = PointerEvent::Up, .button = 1});
  auto* volume = Kind<Slider>(*dialog, L"Preview Volume");
  Check(volume && volume->animateClicks, "preview volume animates clicks");
  Check(Named(*dialog, L"Preview Position") == nullptr, "no duplicated preview timestamp");
  Check(Kind<ScrollView>(*dialog) == nullptr, "export has no scrolling container");
}

void ExportPromptContinuity() {
  Session session;
  session.window.setRoot(std::make_shared<Stack>(true));
  Track track;
  track.path = "C:/missing-export-test.mp3";
  track.format = "MP3"; track.durationSec = 180; track.channels = 2;
  auto dialog = std::make_shared<ExportDialog>(track, nullptr);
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
  Check(popups.size() == 2 && popups.back() == prompt &&
        prompt->a11y.name == L"Save Your Changes?", "cancel returns to unsaved prompt in place");
  Invoke(*prompt, L"Keep Editing");
  Check(session.window.uiaPopups().size() == 1, "keep editing closes only confirmation");
}

void SlidersFollowPresets() {
  Session session;
  session.controller.user.settings.linkSpeedPitch = false;
  auto page = MakeFxPage();
  session.window.setRoot(page);
  Layout(*page);
  auto* speed = Kind<Slider>(*page, L"Speed");
  auto* pitch = Kind<Slider>(*page, L"Pitch");
  Check(speed != nullptr && pitch != nullptr, "FX speed and pitch controls");
  float const start = speed->value();
  Invoke(*page, L"Rush");
  Paint(session, *page);
  Near(speed->value(), start, 1e-5);
  Advance(130);
  Paint(session, *page);
  Check(speed->value() > start && speed->value() < 0.5f, "speed moves through intermediate values");
  Check(pitch->value() > 0.5f && pitch->value() < 0.55f, "pitch moves with speed");
  Advance(300);
  Paint(session, *page);
  Near(speed->value(), 0.5, 1e-5);
  Invoke(*page, L"Reset Speed");
  Advance(400);
  Paint(session, *page);
  Near(speed->value(), start, 1e-5);
  Check(!Named(*page, L"Reset Speed")->a11y.exposed, "reset disappears when back at default");
  Animator::I().setFrameTime(NowMs());
  ApplyTempoPreset(0);
  page->tick();
  Advance(130);
  Paint(session, *page);
  Check(speed->value() < start && speed->value() > (0.85f - 0.5f) / 1.5f,
        "external player shortcuts animate the FX slider");
  speed->onChange(0.5f, true);
  Near(speed->value(), 0.5, 1e-5);
  Near(session.controller.audio.speed(), 1.25, 1e-5);
}
void PresetEditorAndPlayers() {
  Session session;
  auto page = MakeFxPage();
  session.window.setRoot(page);
  Layout(*page);
  ApplyTempoPreset(0);
  Invoke(*page, L"Edit Playback Presets");
  auto popups = session.window.uiaPopups();
  Check(popups.size() == 1, "preset editor opens one card");
  auto* speed = Kind<Slider>(*popups[0], L"Preset Speed");
  Check(speed != nullptr, "editable preset speed");
  speed->onChange(0.6f, true);
  Invoke(*popups[0], L"Save");
  Near(TempoPresetAt(0).speed, 1.4, 1e-5);
  Near(session.controller.audio.speed(), 1.4, 1e-5);
  auto quick = MakeTempoButton(false, 40);
  SyncTempoButton(*quick);
  quick->invoke();
  Near(session.controller.audio.speed(), 1, 1e-5);
  quick->invoke();
  Near(session.controller.audio.speed(), 1.4, 1e-5);
  ShowTempoPresetEditor();
  popups = session.window.uiaPopups();
  Check(popups.size() == 1, "editor reopens");
  Invoke(*popups[0], L"Restore Factory Defaults");
  Invoke(*popups[0], L"Save");
  Check(session.controller.user.settings.tempoPresets == Settings::factoryTempo,
        "all four factory presets restore together");
  Near(session.controller.audio.speed(), 0.85, 1e-5);
  ApplyTempoPreset(-1);
  Near(session.controller.audio.speed(), 1, 1e-5);
  Near(session.controller.audio.pitch(), 1, 1e-5);
}
void ExpandedVisualizerPersists() {
  Session session;
  auto page = MakeFxPage();
  session.window.setRoot(page);
  Layout(*page);
  auto* spectrum = Kind<Spectrum>(*page);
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
  auto restored = MakeFxPage();
  session.window.setRoot(restored);
  Layout(*restored);
  auto* reopened = Kind<Spectrum>(*restored);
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
  auto panel = MakeVisualizerTuningPanel();
  session.window.setRoot(panel);
  PresentVisualizerTuner(*panel, true);
  Advance(300);
  Layout(*panel, 212, 700);
  CompareVisualizerControls(session.window, *panel);
}
void SharedVisualizerBars() {
  Session session;
  auto page = MakeFxPage();
  session.window.setRoot(page);
  for (float width : {700.0f, 1200.0f, 2200.0f}) {
    session.controller.user.settings.fxVisualizerExpanded = false;
    Layout(*page, width);
    Paint(session, *page);
    auto* spectrum = Kind<Spectrum>(*page);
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
  for (auto profile : {VisualizerMode::Resonance, VisualizerMode::Alternative}) {
    LiveVisualizerMode() = profile;
    LiveVisualizerPreset().bars = 1.5f;
    SetVisualizerPreviewWidth(1232);
    Spectrum spectrum;
    spectrum.arrange({.w = 2000, .h = 700});
    Check(spectrum.barCount() == VisualizerBarCount(1232, 1.5f),
          "each profile uses calibrated preview width even when full screen opens first");
  }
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
  Check(PlaybackFxHeight(0.2f) < 0.18f && PlaybackFxHeight(0.6f) < 0.48f &&
            PlaybackFxHeight(1) < 0.9f,
        "FX bars preserve quiet detail and headroom without peak normalization");
  for (auto kind : {ColorKind::Default, ColorKind::NeonPink, ColorKind::Custom}) {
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
      {.name = "export-presets-and-timeline", .run = ExportPresetAndTimeline},
      {.name = "export-prompt-continuity", .run = ExportPromptContinuity},
      {.name = "playback-presentation", .run = PlaybackPresentation},
      {.name = "fx-sliders-follow-presets", .run = SlidersFollowPresets},
      {.name = "fx-edit-presets-and-player-sync", .run = PresetEditorAndPlayers},
      {.name = "fx-expanded-visualizer-persistence", .run = ExpandedVisualizerPersists},
      {.name = "fx-production-visualizer-tuning", .run = ProductionVisualizerControls},
      {.name = "fx-shared-visualizer-bars", .run = SharedVisualizerBars}};
  return cases;
}
}  // namespace vw::tests
