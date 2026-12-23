// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "platform/Smtc.h"
#include "ui/AutomationInternal.h"
#include "ui/LicenseData.h"
#include "ui/NowPlaying.h"
#include "ui/PlayerBar.h"
#include "ui/Reveal.h"
#include "ui/Scroll.h"
#include "ui/Shell.h"
#include "ui/SyncedLyrics.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <limits>
#include <memory>
#include <thread>

namespace vw::tests {
namespace {
using namespace cr;

class UiSession {
 public:
  UiSession() : apartment(COINIT_APARTMENTTHREADED) {
    Check(apartment.ok(), "UI component STA apartment");
    controller.snap = BuildSnapshot({}, 1);
    SetController(&controller);
    WindowOptions options;
    options.hidden = true;
    options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options),
          "create private software-rendered test window");
  }
  ~UiSession() {
    Animator::I().setFrameTime(frameTime);
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  UiSession(const UiSession&) = delete;
  UiSession& operator=(const UiSession&) = delete;
  UiSession(UiSession&&) = delete;
  UiSession& operator=(UiSession&&) = delete;
  const ComApartment apartment;
  Controller controller;
  Window window;
  double const frameTime = FrameTimeMs();
};

Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  Widget* result = nullptr;
  auto const found = std::ranges::find_if(root.children(), [&](const auto& child) {
    result = Named(*child, name);
    return result != nullptr;
  });
  return found == root.children().end() ? nullptr : result;
}

void Layout(Widget& root, float width, float height = 600) {
  root.measure(Size{.w = width, .h = height});
  root.arrange(Rect{.w = width, .h = height});
}

void ResponsiveShellAndFocus() {
  UiSession session;
  const Shell shell(session.window);
  auto const root = shell.root();
  session.window.setRoot(root);
  for (float const width : {800.0f, 1049.0f, 1050.0f, 1119.0f, 1120.0f, 1280.0f, 1600.0f}) {
    Layout(*root, width);
    auto* nav = Named(*root, L"Navigation");
    Check(nav != nullptr, "navigation available");
    Near(nav->bounds().w, width < 1120 ? 76 : 232, 0);
    for (auto const* name : {L"Tracks", L"Albums", L"Artists", L"Genres", L"Playlists",
                             L"Favourites", L"FX Studio", L"Settings"}) {
      auto const* button = Named(*nav, name);
      Check(button != nullptr && button->focusable && button->invokable(),
            "named accessible navigation");
      Check(button->tooltip == (width < 1120 ? name : L""), "compact full-name tooltip");
    }
    Check(Named(*nav, L"Open Audio Files...") == nullptr,
          "file opening does not occupy a navigation row");
    auto const* volume = Named(*root, L"Volume");
    Check(volume != nullptr && volume->visible == (width >= 1050), "volume breakpoint");
    Check(volume->a11y.enabled == (width >= 1050), "hidden volume rejects accessibility input");
  }
  Layout(*root, 1280);
  auto* volume = Named(*root, L"Volume");
  session.window.setFocus(volume);
  Layout(*root, 800);
  Check(session.window.focus() == nullptr, "compact layout retires hidden focus");
}

void AccessibleDisabledAndRetiredControls() {
  UiSession session;
  auto const root = std::make_shared<Widget>();
  auto const slider = std::make_shared<Slider>();
  auto const toggle = std::make_shared<Switch>(false);
  auto const field = std::make_shared<TextInput>();
  root->add(slider);
  root->add(toggle);
  root->add(field);
  session.window.setRoot(root);
  ComPtr<IRangeValueProvider> range;
  ComPtr<IToggleProvider> switchProvider;
  ComPtr<IValueProvider> textProvider;
  ComPtr<IRawElementProviderFragment> fragment;
  {
    gsl::owner<uia_detail::Elem*> element = uia_detail::Elem::makeFor(slider.get());
    Check(element != nullptr, "slider provider created");
    Check(SUCCEEDED(element->QueryInterface(IID_PPV_ARGS(&range))), "range pattern available");
    Check(SUCCEEDED(element->QueryInterface(IID_PPV_ARGS(&fragment))), "fragment available");
    element->Release();
  }
  {
    gsl::owner<uia_detail::Elem*> element = uia_detail::Elem::makeFor(toggle.get());
    Check(element != nullptr && SUCCEEDED(element->QueryInterface(IID_PPV_ARGS(&switchProvider))),
          "toggle pattern available");
    element->Release();
  }
  {
    gsl::owner<uia_detail::Elem*> element = uia_detail::Elem::makeFor(field.get());
    Check(element != nullptr && SUCCEEDED(element->QueryInterface(IID_PPV_ARGS(&textProvider))),
          "value pattern available");
    element->Release();
  }
  Check(range->SetValue(0.6) == S_OK, "accessible value accepted");
  Near(slider->value(), 0.6, 0.000001);
  Check(range->SetValue(std::numeric_limits<double>::quiet_NaN()) == E_INVALIDARG &&
            range->SetValue(2) == E_INVALIDARG,
        "invalid range values rejected");
  slider->setEnabled(false);
  toggle->a11y.enabled = false;
  field->a11y.enabled = false;
  Check(range->SetValue(0.2) == static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED),
        "disabled range cannot change");
  Check(fragment->SetFocus() == static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED),
        "disabled control cannot gain accessible focus");
  Check(
      switchProvider->Toggle() == static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED) && !toggle->isOn(),
      "disabled toggle cannot change");
  Check(textProvider->SetValue(L"forbidden") == static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED),
        "disabled edit cannot change");
  root->visible = false;
  Check(range->SetValue(0.2) == static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE),
        "hidden ancestor retires descendant provider");
  root->visible = true;
  session.window.setRoot(std::make_shared<Widget>());
  Check(range->SetValue(0.2) == static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE),
        "retained provider cannot act on a detached page");
  UiaShutdown();
  UiaRect bounds{};
  Check(fragment->get_BoundingRectangle(&bounds) == static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE),
        "retained provider safely rejects access after shutdown");
  UiaInit(&session.window);
}

void DpiRenderingAndDeviceRecovery() {
  UiSession session;
  auto& gfx = session.window.gfx();
  for (float const dpi : {96.0f, 120.0f, 144.0f, 192.0f}) {
    Check(gfx.begin(dpi), "begin real software rendering at scaled DPI");
    auto const root = std::make_shared<Widget>();
    root->add(std::make_shared<Label>(L"Scale: café 日本語", TextStyle{.size = 18}));
    Layout(*root, 800);
    Painter painter(gfx.dc(), &session.window.text());
    root->paint(painter);
    Check(SUCCEEDED(gfx.dc()->Flush()), "scaled Direct2D/DirectWrite frame has no rendering error");
    gfx.end();
  }
  gfx.resize(1000, 700);
  Check(gfx.resizePending(), "resize retains the previous displayed chain");
  gfx.resize(1100, 750);
  Check(gfx.resizePending(), "a newer size safely supersedes an unpresented replacement");
  Check(gfx.begin(96), "prepare replacement frame");
  gfx.dc()->Clear(D2D1::ColorF(0.2f, 0.3f, 0.4f, 1));
  Check(gfx.end() && !gfx.resizePending(), "only completed presentation attaches new content");
  uint32_t const generation = gfx.generation();
  Check(gfx.recoverDevice() && gfx.generation() == generation + 1,
        "production device recovery recreates resources");
  Check(gfx.begin(96), "recreated device begins another frame");
  gfx.end();
  auto const root = std::make_shared<Widget>();
  session.window.setRoot(root);
  for (auto const size : {SIZE{.cx = 1100, .cy = 720}, SIZE{.cx = 900, .cy = 640}}) {
    Check(SetWindowPos(session.window.hwnd(), nullptr, 0, 0, size.cx, size.cy,
                       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) != FALSE,
          "resize test window");
    RECT client{};
    GetClientRect(session.window.hwnd(), &client);
    Near(root->bounds().w, static_cast<float>(client.right) / session.window.scale(), 0.01);
    Near(root->bounds().h, static_cast<float>(client.bottom) / session.window.scale(), 0.01);
    Check(gfx.width() == static_cast<UINT>(client.right) &&
              gfx.height() == static_cast<UINT>(client.bottom),
          "first resized frame matches client and layout dimensions");
  }
  RECT suggested{.left = 0, .top = 0, .right = 1200, .bottom = 900};
  SendMessageW(session.window.hwnd(), WM_DPICHANGED, MAKEWPARAM(144, 144),
               reinterpret_cast<LPARAM>(&suggested));
  Near(session.window.scale(), 1.5, 0);
  // This injects the app message, not a real OS or monitor scaling transition.
}

void LyricsMeasurementAndHighContrast() {
  const UiSession session;
  auto const lyrics = std::make_shared<SyncedLyrics>();
  std::vector<std::wstring> lines(100, L"Short line");
  lines[1] = std::wstring(200, L'W');
  lines[2].clear();
  auto const measuredGap = [&](const std::vector<std::wstring>& content) {
    lyrics->setLines(content);
    lyrics->setViewport(0, 300);
    Layout(*lyrics, 400);
    return lyrics->centreFor(2) - lyrics->centreFor(1);
  };
  float const wrappedGap = measuredGap(lines);
  Check(wrappedGap > 48, "wrapped lyrics allocate more than a minimum-height row");
  Check(lyrics->children().size() < 25, "lyrics instantiate only viewport neighbours");
  lines[1] = L"Short line";
  float const shortGap = measuredGap(lines);
  Check(wrappedGap > shortGap, "replacing wrapped text recomputes its measured vertical space");
  for (bool const dark : {false, true}) {
    Color const background = Rgb(dark ? 0x000000 : 0xFFFFFF);
    Color const foreground = Rgb(dark ? 0xFFFFFF : 0x000000);
    Palette const palette =
        BuildHighContrastPalette(background, foreground, Rgb(0xFFFF00), Rgb(0), foreground);
    Check(palette.highContrast && palette.dark == dark, "high contrast follows system background");
    Near((Luminance(foreground) + 0.05) / (Luminance(background) + 0.05), dark ? 21 : 1.0 / 21,
         0.00001);
    Check(palette.glowA.a == 0 && palette.glowB.a == 0,
          "decorative glow does not override contrast theme");
  }
}

void SmtcLifecycle() {
  const UiSession session;
  Smtc controls;
  Check(!controls.init(nullptr), "SMTC rejects invalid window before starting a worker");
  for (int cycle = 0; cycle < 3; ++cycle) {
    Check(controls.init(session.window.hwnd()), "start SMTC on private window");
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!controls.ready() && std::chrono::steady_clock::now() < deadline)
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    Check(controls.ready(), "SMTC becomes ready within bounded registration retries");
    Track track;
    track.title = "Synthetic lifecycle fixture";
    controls.setTrack(track, {});
    controls.setPlaying(false);
    controls.clearTrack();
    controls.shutdown();
    Check(!controls.ready() && controls.poll() == MediaCommand::None, "SMTC shutdown clears state");
    controls.shutdown();
  }
}

void MeasuredNavigation() {
  UiSession session;
  std::vector<Track> tracks;
  for (int i = 0; i < 10000; ++i) {
    Track track;
    track.path = "C:\\Synthetic\\" + std::to_string(i) + ".flac";
    track.title = "Synthetic " + std::to_string(i);
    track.artist = "Artist " + std::to_string(i / 100);
    track.album = "Album " + std::to_string(i / 10);
    track.genreRaw = "Vaporwave";
    FinalizeTrack(track);
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
  Shell shell(session.window);
  session.window.setRoot(shell.root());
  auto const measure = [&](Dest destination, const char* phase) {
    auto const start = std::chrono::steady_clock::now();
    shell.navigate(destination);
    Layout(*shell.root(), 1280, 800);
    double const ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::cout << "PERF " << phase << " page=" << static_cast<int>(destination) << " ms=" << ms
              << '\n';
    Check(ms < 2000, "10k-track navigation completes without a multi-second UI stall");
  };
  for (Dest const destination : {Dest::Albums, Dest::Artists, Dest::Genres, Dest::Playlists,
                                 Dest::Favourites, Dest::Effects, Dest::Settings, Dest::Tracks})
    measure(destination, "cold");
  for (Dest const destination :
       {Dest::Albums, Dest::Artists, Dest::Genres, Dest::Settings, Dest::Tracks})
    measure(destination, "warm");
}

// Typing in Settings > Appearance > custom colour: only exactly six hex digits (with or without a
// leading #) may change the saved colour.
void HexColourField() {
  UiSession session;
  Shell shell(session.window);
  session.window.setRoot(shell.root());
  shell.navigate(Dest::Settings);
  Layout(*shell.root(), 1280, 800);
  auto const* const field = dynamic_cast<TextInput*>(Named(*shell.root(), L"Colour as hex"));
  Check(field != nullptr && field->onChange != nullptr, "hex field exists");
  const vw::Settings& st = Ctl().user.settings;
  auto const saved = [&st] {
    std::array<float, 6> all{};
    for (size_t mode = 0; mode < 2; ++mode)
      for (size_t c = 0; c < 3; ++c)
        all[mode * 3 + c] = st.customRgb[mode][c];
    return all;
  };
  auto const before = saved();
  for (const wchar_t* text : {L"", L"#", L"#12345", L"#1234567", L"12345G", L"#12 456", L"+12345",
                              L"0x1234", L"-12345", L" 12345", L"##112233", L"ＡＢＣＤＥＦ"}) {
    field->onChange(text);
    Check(saved() == before, "text that is not six hex digits changes nothing");
  }
  auto const has = [&](float r, float g, float b) {
    auto const all = saved();
    for (size_t mode = 0; mode < 2; ++mode)
      if (std::abs(all[mode * 3] - r) < 0.01f && std::abs(all[mode * 3 + 1] - g) < 0.01f &&
          std::abs(all[mode * 3 + 2] - b) < 0.01f)
        return true;
    return false;
  };
  field->onChange(L"#FF0000");
  Check(has(1, 0, 0), "#FF0000 is saved");
  field->onChange(L"00ff00");
  Check(has(0, 1, 0), "digits without # are saved");
  field->onChange(L"#aBcDeF");
  Check(has(0xAB / 255.0f, 0xCD / 255.0f, 0xEF / 255.0f), "mixed case digits are saved");
}

// Settings > About > Licenses opens the Licenses page: a section for every component that opens
// and closes, and Back returns to Settings.
void LicensesPage() {
  UiSession session;
  Shell shell(session.window);
  session.window.setRoot(shell.root());
  shell.navigate(Dest::Settings);
  Layout(*shell.root(), 1280, 800);
  auto* const open = Named(*shell.root(), L"Licenses");
  Check(open != nullptr && open->invokable(), "the About card has a Licenses button");
  open->invoke();
  Layout(*shell.root(), 1280, 800);
  Check(Named(*shell.root(), L"Licenses page") != nullptr, "the Licenses page is built");
  Check(Named(*shell.root(), L"Vaporwave license text") != nullptr,
        "Vaporwave has its own expandable license section");
  for (const LicenseEntry& entry : LicenseEntries())
    Check(Named(*shell.root(), entry.name) != nullptr, "every component has a section");
  auto* const header = Named(*shell.root(), L"nlohmann/json");
  auto const* const text = Named(*shell.root(), L"nlohmann/json license text");
  Check(header != nullptr && header->invokable() && text != nullptr, "a section has a header");
  auto* reveal = dynamic_cast<Reveal*>(text->parent()->parent());
  Check((reveal != nullptr) && !reveal->visible, "sections start closed");
  Check(Named(*shell.root(), L"Vaporwave icons") == nullptr, "obsolete icon notice removed");
  header->invoke();
  double const opening = NowMs();
  Animator::I().setFrameTime(opening + 50);
  Layout(*shell.root(), 1280, 800);
  float const partial = reveal->bounds().h;
  Animator::I().setFrameTime(opening + 350);
  Layout(*shell.root(), 1280, 800);
  Check(partial > 0 && partial < reveal->bounds().h,
        "license expands through intermediate heights");
  header->invoke();
  Animator::I().setFrameTime(NowMs() + 350);
  (void)reveal->update();
  Layout(*shell.root(), 1280, 800);
  Check(!reveal->visible, "license hides after collapse completes");
  shell.back();
  Layout(*shell.root(), 1280, 800);
}

void OverlayFocusAndScroll() {
  UiSession session;
  const Shell shell(session.window);
  session.window.setRoot(shell.root());
  Layout(*shell.root(), 800);
  auto* const open = Named(*shell.root(), L"Open the full-screen player");
  Check(open != nullptr, "full player expansion control exists");
  session.window.setFocus(open);
  open->invoke();
  auto* const view = dynamic_cast<NowPlayingView*>(Named(*shell.root(), L"Now playing"));
  Check(view != nullptr && view->visible, "full player opens");
  auto const* const info = Named(*view, L"Track Information");
  Check(info != nullptr && info->invokable(), "full player reuses track information dialog");
  Check(!info->a11y.enabled, "track information unavailable without a current track");
  auto const* navigation = Named(*shell.root(), L"Navigation");
  Check(navigation != nullptr, "covered navigation remains owned by shell");
  std::vector<Widget*> exposed;
  uia_detail::CollectChildren(navigation->parent(), exposed);
  Check(exposed.empty(), "covered library and player are removed from accessibility traversal");
  Check(session.window.focus() == Named(*view, L"Close the full-screen player"),
        "opening moves focus into player");
  Animator::I().setFrameTime(NowMs() + 1000);
  Near(view->openness(), 1, 0);
  view->beginDrag();
  Near(view->openness(), 1,
       0);  // beginning a pull must preserve the currently displayed opening fraction
  view->dragTo(0);
  view->endDrag(-1000);
  view->tick();
  Check(!view->visible && session.window.focus() == open,
        "closing restores prior accessible focus");
  auto const scroll = std::make_shared<ScrollView>();
  auto const content = std::make_shared<Stack>(true);
  content->add(std::make_shared<Spacer>(1.0f, 600.0f));
  auto const button = std::make_shared<Button>(L"Offscreen focus target", [] {});
  content->add(button);
  scroll->setContent(content);
  session.window.setRoot(scroll);
  Layout(*scroll, 400, 200);
  session.window.setFocus(button.get());
  Check(scroll->offset() > 400, "focus scrolls an offscreen control into view");
  Point const at = button->toWindow(Point{});
  Check(at.y >= 0 && at.y + button->bounds().h <= 201, "focused control is inside the viewport");
}

}  // namespace

std::span<const Case> UiCases() {
  static const Case cases[] = {
      {.name = "responsive-shell-focus", .run = ResponsiveShellAndFocus},
      {.name = "accessible-disabled-retired", .run = AccessibleDisabledAndRetiredControls},
      {.name = "dpi-render-device-recovery", .run = DpiRenderingAndDeviceRecovery},
      {.name = "lyrics-contrast", .run = LyricsMeasurementAndHighContrast},
      {.name = "smtc-lifecycle", .run = SmtcLifecycle},
      {.name = "measured-navigation", .run = MeasuredNavigation},
      {.name = "hex-colour-field", .run = HexColourField},
      {.name = "licenses-page", .run = LicensesPage},
      {.name = "overlay-focus-scroll", .run = OverlayFocusAndScroll}};
  return cases;
}

}  // namespace vw::tests
