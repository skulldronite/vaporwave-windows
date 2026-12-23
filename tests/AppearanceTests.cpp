// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "ui/DefaultArt.h"
#include "ui/EmptyState.h"
#include "ui/FirstFound.h"
#include "ui/FxLayout.h"
#include "ui/Panels.h"
#include "ui/Reveal.h"
#include "ui/SettingsInternal.h"
#include "ui/Shell.h"
#include "ui/Spotlights.h"
#include "ui/TrackList.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <memory>
#include <numeric>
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
    Check(apartment.ok(), "appearance test apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = true;
    options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "appearance test window");
  }
  ~Session() {
    Animator::I().setFrameTime(frameTime);
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  double const frameTime = FrameTimeMs();
  const ComApartment apartment;
  Controller controller;
  Window window;
};

Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  return cr::FirstFound(root.children(), [&](auto const& child) { return Named(*child, name); });
}

void ArtworkChoices() {
  Session session;
  auto const page = std::make_shared<settings_detail::SettingsPage>();
  session.window.setRoot(page);
  Check(Named(*page, L"Default album art hue") == nullptr &&
            Named(*page, L"Follow theme default album art") == nullptr,
        "separate artwork customization is removed");
  auto& st = session.controller.user.settings;
  for (int const appearance : {1, 2}) {
    st.appearance = appearance;
    for (int const kind : {0, 1, 2}) {
      int const mode = appearance == 1 ? 0 : 1;
      st.colorKind[mode] = kind;
      st.customRgb[mode][0] = 0.12f;
      st.customRgb[mode][1] = 0.73f;
      st.customRgb[mode][2] = 0.46f;
      session.window.applyTheme();
      float rgb[3]{};
      Check(NoArtAccent(rgb), "missing art exposes its theme accent");
      Near(rgb[0], Pal().primary.r, 1e-6);
      Near(rgb[1], Pal().primary.g, 1e-6);
      Near(rgb[2], Pal().primary.b, 1e-6);
      page->measure({.w = 1200, .h = 800});
      page->arrange({.w = 1200, .h = 800});
      Check(session.window.gfx().begin(96), "begin artwork frame");
      Painter painter(session.window.gfx().dc(), &session.window.text());
      page->paint(painter);
      DrawNoArt(painter, {.w = 300, .h = 300}, 20);
      Check(SUCCEEDED(painter.dc()->Flush()), "accent artwork renders in both themes");
      session.window.gfx().end();
    }
  }
}

// The timer runs at 30 Hz; layout must also follow frames rendered between those ticks.
class MeasuredReveal : public Reveal {
 public:
  explicit MeasuredReveal(std::shared_ptr<Widget> body) : Reveal(std::move(body)) {}
  void paint(Painter& p) override {
    if (shownHeight() > 1 && shownHeight() < 205) {
      ++frames;
      if (std::abs(bounds().h - shownHeight()) > 0.01f) ++staleFrames;
    }
    Reveal::paint(p);
  }
  int frames = 0, staleFrames = 0;
};

void RevealFollowsFrames() {
  MSG pending{};
  while (PeekMessageW(&pending, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE) != 0) {}
  Session session;
  auto const body = std::make_shared<Widget>();
  body->height = 200;
  auto const reveal = std::make_shared<MeasuredReveal>(body);
  auto const root = std::make_shared<Stack>(true);
  root->add(reveal);
  session.window.setRoot(root);
  reveal->setOpen(true);
  double const start = NowMs();
  session.window.onTick = [&](double) {
    if (reveal->update()) Widget::invalidateLayout();
    if (NowMs() - start > 500) DestroyWindow(session.window.hwnd());
  };
  session.window.run();
  Check(reveal->frames > 0, "opening reveal produced animation frames");
  Check(reveal->staleFrames == 0, "every animated frame uses the current reveal height");
  root->spacing = 16;
  auto const tail = std::make_shared<Widget>();
  tail->height = 20;
  root->add(tail);
  reveal->setOpen(true, false);
  reveal->setOpen(false);
  Animator::I().setFrameTime(FrameTimeMs() + 300);
  root->measure(Size{.w = 400, .h = 600});
  root->arrange(Rect{.w = 400, .h = 600});
  float const beforeHidden = tail->bounds().y;
  (void)reveal->update();
  root->measure(Size{.w = 400, .h = 600});
  root->arrange(Rect{.w = 400, .h = 600});
  Near(tail->bounds().y, beforeHidden, 0.01);
}

template <class T>
T* FindKind(Widget& root) {
  if (auto* found = dynamic_cast<T*>(&root)) return found;
  return cr::FirstFound(root.children(), [&](auto const& child) { return FindKind<T>(*child); });
}

void MotionLibrary(Session& session) {
  std::vector<Track> tracks;
  for (int i = 0; i < 80; ++i) {
    Track track;
    track.path = "C:\\Synthetic\\motion-" + std::to_string(i) + ".wav";
    track.title = "Track " + std::to_string(i);
    track.artist = "Artist";
    track.album = "Album";
    track.genreRaw = "Vaporwave";
    track.durationSec = 120;
    track.dateAdded = 1796911154;
    FinalizeTrack(track);
    session.controller.user.stats[track.id] = {.count = 1, .last = 1796911154};
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
}

void MotionLayout(Widget& page, float width = 1100, float height = 520) {
  page.measure(Size{.w = width, .h = height});
  page.arrange(Rect{.w = width, .h = height});
}

int TrackWidgets(Widget& root) {
  return std::accumulate(root.children().begin(), root.children().end(),
                         dynamic_cast<TrackRow*>(&root) != nullptr ? 1 : 0,
                         [](int count, auto const& child) { return count + TrackWidgets(*child); });
}

void HeadersScrollWithTracks() {
  Session session;
  MotionLibrary(session);
  auto const& snap = *session.controller.snap;
  std::array<Detail, 6> const details = {
      Detail{.kind = Detail::Album, .key = snap.tracks[0].albumKey},
      Detail{.kind = Detail::Artist, .key = "Artist"},
      Detail{.kind = Detail::Genre, .key = "Vaporwave"},
      Detail{.kind = Detail::Spotlight, .key = {}, .id = 0},
      Detail{.kind = Detail::Spotlight, .key = {}, .id = 1},
      Detail{.kind = Detail::Spotlight, .key = {}, .id = 2}};
  for (auto const& detail : details) {
    auto const page = MakeDetailPage(detail, [] {});
    session.window.setRoot(page);
    MotionLayout(*page);
    auto* list = FindKind<TrackList>(*page);
    auto const* back = Named(*page, L"Back");
    Check(list != nullptr && back != nullptr && list->indices().size() == 80,
          "requested detail page has tracks and its header");
    if (detail.kind == Detail::Spotlight) {
      auto const* row = FindKind<TrackRow>(*page);
      auto const* header = back->parent();
      Check(row != nullptr &&
                row->toWindow(Point{}).y < header->toWindow(Point{}).y + header->bounds().h + 92,
            "hidden spotlight empty state leaves no blank gap under the header");
    }
    float const before = back->toWindow(Point{}).y;
    list->scrollTo(180, false);
    Near(back->toWindow(Point{}).y, before - 180, 0.01);
    Check(TrackWidgets(*page) < 24, "scrolling headers preserve track virtualization");
    list->scrollTo(0, false);
    Near(back->toWindow(Point{}).y, before, 0.01);
  }
  auto const empty = MakeSpotlightPage(SpotlightKind::RecentlyPlayed, [] {});
  session.controller.user.stats.clear();
  session.controller.notifyUserChanged();
  empty->tick();
  MotionLayout(*empty);
  Check(Named(*empty, L"Back") != nullptr && FindKind<TrackList>(*empty)->visible,
        "empty spotlight keeps its scrolling header and back action");
}

void FxReclaimsSubtitleSpace() {
  Session session;
  auto const page = MakeFxPage();
  session.window.setRoot(page);
  Check(Named(*page, L"Shape the sound: tempo, pitch and the equaliser") == nullptr,
        "FX subtitle is absent");
  auto const* spectrum = FindKind<Spectrum>(*page);
  Check(spectrum != nullptr, "FX visualizer exists");
  Label* title = nullptr;
  std::function<void(Widget&)> findTitle = [&](Widget& widget) {
    if (auto* label = dynamic_cast<Label*>(&widget); label && label->text() == L"FX Studio")
      title = label;
    for (auto const& child : widget.children())
      findTitle(*child);
  };
  findTitle(*page);
  Check(title != nullptr && title->parent() != nullptr, "FX title has a header");
  for (auto const size : {Size{.w = 1100, .h = 700}, Size{.w = 900, .h = 540}}) {
    MotionLayout(*page, size.w, size.h);
    float const freed = spectrum->bounds().h;
    auto const subtitle = std::make_shared<Label>(
        L"Shape the sound: tempo, pitch and the equaliser", TextStyle{.size = 13.5f}, true);
    title->parent()->add(subtitle);
    MotionLayout(*page, size.w, size.h);
    Check(freed > spectrum->bounds().h + 15,
          "recovered subtitle space increases visualizer height at both layout sizes");
    title->parent()->remove(subtitle.get());
    MotionLayout(*page, size.w, size.h);
    Near(spectrum->bounds().h, freed, 0.01);
  }
}

void FxResponsiveLayout() {
  Session session;
  auto const page = MakeFxPage();
  session.window.setRoot(page);
  auto* spectrum = FindKind<Spectrum>(*page);
  auto const* header = FindKind<FxEqHeader>(*page);
  auto* tempo = Named(*page, L"Tempo & Pitch")->parent()->parent();
  auto* eq = header->parent();
  auto* custom = Named(*page, L"My equaliser presets");
  auto* flat = Named(*page, L"Flat");
  Check(custom != nullptr && custom->invokable(), "saved presets always accessible");
  for (float width : {1500.0f, 900.0f}) {
    MotionLayout(*page, width, 700);
    float const height = tempo->bounds().h;
    auto const* frequency = Named(*page, L"16k");
    auto const* eqPanel = dynamic_cast<Panel*>(eq);
    Check((frequency != nullptr) && (eqPanel != nullptr),
          "equaliser has its bottom frequency label and panel");
    Near(eq->toWindow(Point{}).y + height - frequency->toWindow(Point{}).y - frequency->bounds().h,
         eqPanel->padding.b, 0.1);
    float const visualHeight = spectrum->bounds().h;
    Near(eq->bounds().h, height, 0.01);
    MotionLayout(*page, width, 1200);
    Near(tempo->bounds().h, height, 0.01);
    Near(eq->bounds().h, height, 0.01);
    Near(spectrum->bounds().h - visualHeight, 500, 0.01);
    float const titleY = Named(*page, L"Equaliser")->toWindow(Point{}).y;
    float const presetY = flat->toWindow(Point{}).y;
    Check(width > 1000 ? std::abs(titleY - presetY) < 8 : presetY > titleY + 24,
          "presets share the wide title row and fall below it only when narrow");
    auto const stable = [&] {
      MotionLayout(*page, width, 1200);
      Near(tempo->bounds().h, height, 0.01);
      Near(eq->bounds().h, height, 0.01);
      Near(spectrum->bounds().h, visualHeight + 500, 0.01);
    };
    Named(*page, L"Mellow")->invoke();
    page->tick();
    stable();
    auto const* speed = FindKind<Slider>(*Named(*page, L"Speed")->parent()->parent());
    Check(speed != nullptr, "tempo slider exists");
    speed->onChange(0.6f, false);
    page->tick();
    stable();
    Named(*page, L"Rock")->invoke();
    page->tick();
    stable();
    auto const* slider = dynamic_cast<Slider*>(Named(*page, L"Equaliser band 32 Hz"));
    Check(slider != nullptr, "first equaliser slider exists");
    for (float const value : {0.25f, 0.75f, 1.0f}) {
      slider->onChange(value, false);
      page->tick();
      stable();
    }
    auto& saved = session.controller.user.settings.eqPresets;
    saved = {{.name = "Headphones", .gains = {1, 2, 3}}, {.name = "Speakers", .gains = {4, 3, 2}}};
    custom->invoke();
    auto popups = session.window.uiaPopups();
    Check(popups.size() == 1 && (Named(*popups[0], L"Headphones") != nullptr) &&
              (Named(*popups[0], L"Speakers") != nullptr) &&
              (Named(*popups[0], L"Save current sound as...") != nullptr),
          "custom icon opens multiple saved sounds and save action");
    stable();
    Named(*popups[0], L"Speakers")->invoke();
    page->tick();
    Near(session.controller.audio.eqGain(0), 4, 0.01);
    Check(custom->tooltip == L"My presets: Speakers", "custom tooltip names the selected sound");
    stable();
    custom->invoke();
    popups = session.window.uiaPopups();
    Check(popups.size() == 1 && (Named(*popups[0], L"Rename \"Speakers\"...") != nullptr) &&
              (Named(*popups[0], L"Delete \"Speakers\"") != nullptr),
          "saved-sound management remains available");
    session.window.closePopups();
    flat->invoke();
    page->tick();
    stable();
    MotionLayout(*page, width, 300);
    Near(spectrum->bounds().h, 120, 0.01);
    auto* scroll = FindKind<ScrollView>(*page);
    scroll->scrollTo(1e6f, false);
    Check(scroll->offset() > 0, "short pages scroll instead of squeezing their controls");
    scroll->scrollTo(0, false);
  }
}

void FavouriteRemovalLifecycle() {
  Session session;
  MotionLibrary(session);
  auto const snap = session.controller.snap;
  std::array<TrackId, 3> const ids = {snap->tracks[0].id, snap->tracks[1].id, snap->tracks[2].id};
  session.controller.user.favourites = {ids[0], ids[1], ids[2]};
  auto const page = MakeTracksPage(true);
  session.window.setRoot(page);
  MotionLayout(*page);
  auto* list = FindKind<TrackList>(*page);
  Check(list != nullptr && list->indices().size() == 3, "three favourites initially visible");
  std::wstring const keepName = Wide(snap->tracks[2].title + ", " + snap->tracks[2].artist);
  auto* keep = Named(*page, keepName);
  Check(keep != nullptr, "remaining row is realized");
  auto* departing = Named(*page, Wide(snap->tracks[0].title + ", " + snap->tracks[0].artist));
  session.window.setFocus(departing);
  list->setIndices(list->indices(), true);  // A pending rebind may coincide with expiry.
  list->beginRemoval(ids[0]);
  MotionLayout(*page);
  Check(session.window.focus() == nullptr, "pending focus restore cannot target a departing row");
  Check(list->finishRemovals(), "a restored favourite cancels an active departure");
  MotionLayout(*page);
  keep = Named(*page, keepName);
  session.window.setFocus(keep);
  for (auto const id : ids)
    list->onHeart(id);
  list->onHeart(ids[2]);
  Check(list->ringStart(ids[2]) == 0 && session.controller.user.favourites.size() == 3,
        "countdown cancellation preserves favourite before expiry");
  std::this_thread::sleep_for(std::chrono::milliseconds(5030));
  page->tick();
  Check(session.controller.user.favourites.size() == 1 && list->indices().size() == 3,
        "expired favourites remain visible for their departure animation");
  page->tick();
  Animator::I().setFrameTime(NowMs());
  MotionLayout(*page);
  float const before = Named(*page, keepName)->toWindow(Point{}).y;
  Animator::I().setFrameTime(NowMs() + 150);
  MotionLayout(*page);
  Check(Named(*page, keepName)->toWindow(Point{}).y < before - 30,
        "overlapping departures smoothly collapse both row gaps");
  Check(session.window.gfx().begin(96), "begin departing-row frame");
  {
    Painter painter(session.window.gfx().dc(), &session.window.text());
    page->paint(painter);
    HRESULT const result = painter.dc()->Flush();
    Check(SUCCEEDED(result),
          std::format("row fade/slide rendering HRESULT: {:08X}", static_cast<uint32_t>(result)));
  }
  session.window.gfx().end();
  std::this_thread::sleep_for(std::chrono::milliseconds(340));
  Animator::I().setFrameTime(NowMs());
  page->tick();
  MotionLayout(*page);
  Check(list->indices().size() == 1 && session.window.focus() == Named(*page, keepName),
        "completion removes departed rows and preserves focus on the remaining song");
  list->onHeart(ids[2]);
  std::this_thread::sleep_for(std::chrono::milliseconds(5030));
  page->tick();
  Check(list->visible && list->indices().size() == 1,
        "last row stays visible through its departure");
  std::this_thread::sleep_for(std::chrono::milliseconds(340));
  Animator::I().setFrameTime(NowMs());
  page->tick();
  MotionLayout(*page);
  auto const* empty = FindKind<EmptyState>(*page);
  Check(list->indices().empty() && !list->visible && empty != nullptr && empty->visible,
        "last departure transitions into the empty state");
  Check(session.window.gfx().begin(96), "begin empty transition frame");
  Painter painter(session.window.gfx().dc(), &session.window.text());
  page->paint(painter);
  Check(SUCCEEDED(painter.dc()->Flush()), "empty transition renders without errors");
  session.window.gfx().end();
}

}  // namespace

std::span<const Case> AppearanceCases() {
  static const Case cases[] = {
      {.name = "native-theme-icons", .run = WindowIconChecks},
      {.name = "audio-protection-settings", .run = ProtectionSettingsUiChecks},
      {.name = "default-art-follows-accent", .run = ArtworkChoices},
      {.name = "reveal-follows-frames", .run = RevealFollowsFrames},
      {.name = "headers-scroll-with-tracks", .run = HeadersScrollWithTracks},
      {.name = "fx-reclaims-subtitle-space", .run = FxReclaimsSubtitleSpace},
      {.name = "fx-responsive-controls-and-presets", .run = FxResponsiveLayout},
      {.name = "favourite-removal-lifecycle", .run = FavouriteRemovalLifecycle}};
  return cases;
}

}  // namespace vw::tests
