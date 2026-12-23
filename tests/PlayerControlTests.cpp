// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "ui/FirstFound.h"
#include "ui/NowPlayingInternal.h"
#include "ui/ShellInternal.h"
#include "ui/TempoModes.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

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
    Check(apartment.ok(), "player test apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "player test window");
  }
  ~Session() {
    Animator::I().setFrameTime(time);
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  double const time = FrameTimeMs();
  ComApartment apartment;
  Controller controller;
  Window window;
};

std::vector<unsigned char> ReadPixels(ID2D1DeviceContext* dc, ID2D1Bitmap1* source) {
  auto const size = source->GetPixelSize();
  ComPtr<ID2D1Bitmap1> read;
  auto const props = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(size, nullptr, 0, props, &read)), "readback bitmap");
  Check(SUCCEEDED(read->CopyFromBitmap(nullptr, source, nullptr)), "copy rendered pixels");
  D2D1_MAPPED_RECT map{};
  Check(SUCCEEDED(read->Map(D2D1_MAP_OPTIONS_READ, &map)), "map rendered pixels");
  std::vector<unsigned char> pixels;
  for (UINT y = 0; y < size.height; ++y)
    pixels.insert(
        pixels.end(), map.bits + static_cast<size_t>(y * map.pitch),
        map.bits + static_cast<size_t>(y * map.pitch) + static_cast<size_t>(size.width * 4));
  Check(SUCCEEDED(read->Unmap()), "unmap rendered pixels");
  return pixels;
}

void GlowIndependentOfDpi() {
  Session session;
  auto const& gfx = session.window.gfx();
  auto* dc = gfx.dc();
  using Masks = now_playing_detail::GlowMasks;
  for (auto const [blur, side] : {std::pair{Masks::kWideBlur, Masks::kWideSize},
                                  std::pair{Masks::kTightBlur, Masks::kTightSize}}) {
    dc->SetDpi(96, 96);
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    auto const reference = now_playing_detail::MakeMask(gfx, blur, side);
    Check(reference != nullptr, "reference glow mask");
    auto const pixels = ReadPixels(dc, reference.Get());
    UINT const size = reference->GetPixelSize().width;
    auto const alpha = [&](UINT x, UINT y) {
      return pixels[(static_cast<size_t>(y) * size + x) * 4 + 3];
    };
    Check(alpha(size / 2, size / 2) > 200, "glow has a solid centre");
    for (UINT i = 0; i < size; ++i) {
      Check(alpha(i, 0) < 3 && alpha(i, size - 1) < 3 && alpha(0, i) < 3 && alpha(size - 1, i) < 3,
            "all four glow edges fade to transparent");
      Near(alpha(i, size / 2), alpha(size - 1 - i, size / 2), 2);
    }
    for (float const dpi : {96.0f, 120.0f, 144.0f, 192.0f}) {
      dc->SetDpi(dpi, dpi);
      auto const transform =
          D2D1::Matrix3x2F::Scale(1.2f, 0.9f) * D2D1::Matrix3x2F::Translation(17, 29);
      dc->SetTransform(transform);
      auto const mask = now_playing_detail::MakeMask(gfx, blur, side);
      Check(mask != nullptr, "scaled glow mask");
      float x = 0, y = 0;
      dc->GetDpi(&x, &y);
      Near(x, dpi, 0);
      Near(y, dpi, 0);
      D2D1_MATRIX_3X2_F restored{};
      dc->GetTransform(&restored);
      Near(restored._11, transform._11, 0);
      Near(restored._22, transform._22, 0);
      Near(restored._31, transform._31, 0);
      Near(restored._32, transform._32, 0);
      Check(ReadPixels(dc, mask.Get()) == pixels,
            "glow pixels independent of inherited DPI/transform");
    }
  }
}

void TempoChoicesSynchronize() {
  Session session;
  auto const root = std::make_shared<Widget>();
  auto const slow = MakeTempoButton(false, 36), fullSlow = MakeTempoButton(false, 40);
  auto const fast = MakeTempoButton(true, 36), fullFast = MakeTempoButton(true, 40);
  for (auto const& button : {slow, fullSlow, fast, fullFast})
    root->add(button);
  session.window.setRoot(root);
  auto& audio = session.controller.audio;
  for (auto const [speed, pitch] : {std::pair{0.90f, 0.95f}, std::pair{0.85f, 0.85f},
                                    std::pair{1.20f, 1.05f}, std::pair{1.25f, 1.25f}}) {
    audio.setSpeed(speed);
    audio.setPitch(pitch);
    for (auto const& button : {slow, fullSlow, fast, fullFast})
      SyncTempoButton(*button);
    bool const low = speed < 1;
    auto const main = low ? slow : fast;
    auto const other = low ? fullSlow : fullFast;
    Check(main->a11y.name == other->a11y.name, "both players adopt FX Studio selection");
    Check(main->tooltip == main->a11y.name + L": Click to switch off, arrow for options.",
          "active tooltip explains the off action");
    main->invoke();
    Near(audio.speed(), 1, 0.001);
    Near(audio.pitch(), 1, 0.001);
    SyncTempoButton(*other);
    Check(other->tooltip == other->a11y.name + (low ? L": Click to slow, arrow for options."
                                                    : L": Click to speed up, arrow for options."),
          "inactive tooltip explains the remembered preset");
    other->invoke();
    Near(audio.speed(), speed, 0.001);
    Near(audio.pitch(), pitch, 0.001);
    Near(session.controller.user.settings.pitch, pitch, 0.001);
    main->arrange(Rect{.w = 44, .h = 36});
    Check(main->hitTest(Point{.x = 37, .y = 18}) != main.get(), "chevron is a separate target");
    Check(main->hitTest(Point{.x = 15, .y = 18}) == main.get(), "main icon keeps one-click toggle");
  }
}

std::vector<unsigned char> Render(Session& session, Widget& button, UINT width = 44,
                                  UINT height = 44) {
  auto* dc = session.window.gfx().dc();
  ComPtr<ID2D1Bitmap1> target;
  auto const props = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_TARGET,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0, props, &target)),
        "icon target");
  dc->SetTarget(target.Get());
  dc->SetDpi(96, 96);
  dc->SetTransform(D2D1::Matrix3x2F::Identity());
  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0, 0, 0, 0));
  Painter painter(dc, &session.window.text());
  button.paint(painter);
  Check(SUCCEEDED(dc->EndDraw()), "animated vector icon renders");
  dc->SetTarget(nullptr);
  return ReadPixels(dc, target.Get());
}

void TempoMenuLayoutAndChevron() {
  Session session;
  auto const root = std::make_shared<Widget>();
  auto const slow = MakeTempoButton(false, 36), fast = MakeTempoButton(true, 36);
  root->add(slow);
  root->add(fast);
  session.window.setRoot(root);
  auto const collect = [](auto&& self, Widget& widget, std::vector<Widget*>& rows) -> void {
    if (widget.a11y.role == Role::MenuItem) rows.push_back(&widget);
    for (auto const& child : widget.children())
      self(self, *child, rows);
  };
  for (bool const high : {false, true}) {
    auto const button = high ? fast : slow;
    button->arrange(Rect{.x = 300, .y = 300, .w = 44, .h = 36});
    auto const closed = Render(session, *button);
    button->hover(true);
    button->children().front()->hover(true);
    Animator::I().setFrameTime(NowMs() + 300);
    Check(Render(session, *button) == closed, "tempo hover adds no overlapping discs");
    button->children().front()->invoke();
    auto const popups = session.window.uiaPopups();
    Check(popups.size() == 1, "tempo opens one menu");
    Check(popups[0]->bounds().w <= 130, "label-only menu has compact width");
    auto const menuRect = popups[0]->bounds();
    Near(high ? menuRect.x : menuRect.x + menuRect.w, high ? 300 : 330, 0.01);
    Check(menuRect.y + menuRect.h <= 300, "tempo menu stays above transport");
    std::vector<Widget*> rows;
    collect(collect, *popups[0], rows);
    Check(rows.size() == 3 && rows[0]->a11y.name == L"Normal", "Normal is first");
    Check(rows[1]->a11y.name == (high ? L"Rush" : L"Mellow") &&
              rows[2]->a11y.name == (high ? L"Nightcore" : L"Slowed"),
          "gentle then stronger mode");
    for (auto const* row : rows)
      Check(row->a11y.description.empty(), "no menu descriptions");
    Animator::I().setFrameTime(NowMs() + 300);
    Check(Render(session, *button) != closed, "chevron rotates on opening");
    session.window.closePopups();
    Animator::I().setFrameTime(NowMs() + 300);
    Check(Render(session, *button) == closed, "chevron returns on dismissal");
  }
}

void TempoIconsReturnToNormal() {
  Session session;
  for (bool const fast : {false, true}) {
    auto const button = MakeTempoButton(fast, 36);
    session.window.setRoot(button);
    button->arrange(Rect{.w = 44, .h = 36});
    auto& audio = session.controller.audio;
    audio.setSpeed(1);
    audio.setPitch(1);
    SyncTempoButton(*button);
    Animator::I().setFrameTime(NowMs() + 400);
    auto const normal = Render(session, *button);
    audio.setSpeed(fast ? 1.25f : 0.85f);
    audio.setPitch(fast ? 1.25f : 0.85f);
    SyncTempoButton(*button);
    double const start = NowMs();
    Animator::I().setFrameTime(start + 120);
    auto const between = Render(session, *button);
    Animator::I().setFrameTime(start + 400);
    auto const active = Render(session, *button);
    Check(between != normal && between != active, "tempo shape has intermediate frames");
    button->invoke();
    Animator::I().setFrameTime(NowMs() + 400);
    Check(Render(session, *button) == normal, "Normal restores simple unfilled icon");
    button->invoke();
    Animator::I().setFrameTime(NowMs() + 400);
    Check(Render(session, *button) == active, "reactivation restores remembered icon stage");
  }
}

void PageEntranceMatchesReference() {
  Session session;
  session.controller.snap = BuildSnapshot({}, 1);
  Shell shell(session.window);
  auto const root = shell.root();
  session.window.setRoot(root);
  root->measure(Size{.w = 1280, .h = 800});
  root->arrange(Rect{.w = 1280, .h = 800});
  auto const find = [](auto&& self, Widget& widget) -> PageHost* {
    if (auto* host = dynamic_cast<PageHost*>(&widget)) return host;
    return cr::FirstFound(widget.children(), [&](auto const& child) { return self(self, *child); });
  };
  auto* host = find(find, *root);
  Check(host != nullptr, "shared navigation host exists");
  UINT const width = static_cast<UINT>(host->bounds().w);
  UINT const height = static_cast<UINT>(host->bounds().h);
  for (auto const dest : {Dest::Albums, Dest::Artists, Dest::Genres, Dest::Playlists,
                          Dest::Favourites, Dest::Tracks, Dest::Effects, Dest::Settings}) {
    Animator::I().setFrameTime(NowMs() + 500);
    shell.tick(0);
    shell.navigate(dest);
    root->arrange(Rect{.w = 1280, .h = 800});
    double const start = NowMs();
    Animator::I().setFrameTime(start + 40);
    auto const outgoing = Render(session, *host, width, height);
    Check(host->hitTest(Point{.x = -2, .y = 50}) == nullptr,
          "outgoing page cannot intercept sidebar input outside its bounds");
    Check(host->hitTest(Point{.x = 50, .y = 50}) == host,
          "outgoing page rejects clicks during its 90ms fade");
    Animator::I().setFrameTime(start + 180);
    auto const incoming = Render(session, *host, width, height);
    Animator::I().setFrameTime(start + 400);
    auto const settled = Render(session, *host, width, height);
    Check(outgoing != incoming && incoming != settled,
          "fade out / rising entrance / settled frames");
    Check(host->hitTest(Point{.x = 50, .y = 50}) != host,
          "incoming page receives clicks after transition");
  }
}

void InlineHeartCursorAppliesImmediately() {
  Session session;
  auto const root = std::make_shared<Widget>();
  auto const row = std::make_shared<TrackRow>();
  root->add(row);
  session.window.setRoot(root);
  root->arrange({.w = 300, .h = 100});
  row->arrange({.w = 300, .h = 56});
  row->setHeart(true, true, 0);
  auto const move = [&](int x, int y, LPCWSTR expected) {
    LPARAM const at = MAKELPARAM(static_cast<int>(x * session.window.scale()),
                                 static_cast<int>(y * session.window.scale()));
    SendMessageW(session.window.hwnd(), WM_MOUSEMOVE, 0, at);
    // No second WM_SETCURSOR: stopping on the first move must already show the hand.
    Check(GetCursor() == LoadCursorW(nullptr, expected),
          "inline cursor applies on this pointer event");
  };
  SetCursor(LoadCursorW(nullptr, IDC_ARROW));
  move(20, 80, IDC_ARROW);
  move(228, 28, IDC_HAND);
  row->setHeart(true, false, NowMs());
  move(228, 28, IDC_HAND);
  row->setRemovalStart(NowMs());
  move(228, 28, IDC_HAND);
  row->arrange({.y = 65, .w = 300, .h = 56});
  move(228, 28, IDC_ARROW);
}

void TempoHoverCursorSurvivesChildExit() {
  Session session;
  auto const root = std::make_shared<Widget>();
  session.window.setRoot(root);
  auto const move = [&](int x, int y, LPCWSTR expected) {
    auto const scale = session.window.scale();
    LPARAM const at = MAKELPARAM(static_cast<int>(x * scale), static_cast<int>(y * scale));
    SendMessageW(session.window.hwnd(), WM_MOUSEMOVE, 0, at);
    SendMessageW(session.window.hwnd(), WM_SETCURSOR, 0, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    Check(GetCursor() == LoadCursorW(nullptr, expected), "tempo hover cursor matches target");
  };
  for (float const height : {36.0f, 40.0f}) {
    for (bool const fast : {false, true}) {
      auto const button = MakeTempoButton(fast, height);
      root->add(button);
      root->arrange(Rect{.w = 160, .h = 100});
      button->arrange(Rect{.x = 10, .y = 10, .w = 44, .h = height});
      for (int pass = 0; pass < 3; ++pass) {
        move(100, 80, IDC_ARROW);
        move(20, 20, IDC_HAND);
        move(48, 20, IDC_HAND);
        move(20, 20, IDC_HAND);
        move(100, 80, IDC_ARROW);
        move(48, 20, IDC_HAND);
        move(20, 20, IDC_HAND);
      }
      move(100, 80, IDC_ARROW);
      root->remove(button.get());
    }
  }
}

void TransportPathsAnimate() {
  Session session;
  int clicks = 0;
  auto const shuffle = std::make_shared<IconButton>(L"", 24.0f, 44.0f, [&] { ++clicks; });
  session.window.setRoot(shuffle);
  shuffle->arrange(Rect{.w = 44, .h = 44});
  shuffle->setShuffleState(false, false);
  auto const rest = Render(session, *shuffle);
  for (bool const enabled : {true, false}) {
    shuffle->invoke();
    shuffle->setShuffleState(enabled, true);
    double const start = NowMs();
    Animator::I().setFrameTime(start + 350);
    auto const mid = Render(session, *shuffle);
    Animator::I().setFrameTime(start + 410);
    Check(mid != Render(session, *shuffle), "shuffle highlight travels visibly along the lanes");
    Animator::I().setFrameTime(start + 800);
    Animator::I().tick();
    Check(mid != Render(session, *shuffle) && mid != rest,
          "shuffle highlight finishes on either toggle");
  }
  Check(clicks == 2, "transport animation never invokes an extra action");
  auto const repeat = std::make_shared<IconButton>(L"", 24.0f, 44.0f, [] {});
  session.window.setRoot(repeat);
  repeat->arrange(Rect{.w = 44, .h = 44});
  repeat->setRepeatState(0, false);
  for (int const mode : {1, 2, 0}) {
    repeat->setRepeatState(mode, true);
    double const start = NowMs();
    Animator::I().setFrameTime(start + 220);
    auto const mid = Render(session, *repeat);
    Animator::I().setFrameTime(start + 750);
    Animator::I().tick();
    Check(mid != Render(session, *repeat), "repeat arrows travel around loop");
    const auto* expected = mode == 1 ? L"Repeat all" : L"Repeat one";
    if (mode == 0) expected = L"Repeat off";
    Check(repeat->a11y.name == expected, "repeat exposes its current state");
  }
}
}  // namespace
std::span<const Case> PlayerControlCases() {
  static const Case cases[] = {
      {.name = "accent-role-frame-cadence", .run = AccentRoleMotionChecks},
      {.name = "sort-pill-motion", .run = SortPillMotionChecks},
      {.name = "track-current-colour-motion", .run = TrackCurrentMotionChecks},
      {.name = "card-press-feedback", .run = CardPressChecks},
      {.name = "search-title-glyph-motion", .run = SearchTitleMotionChecks},
      {.name = "queue-entry-and-track-follow", .run = QueueEntryMotionChecks},
      {.name = "heart-fill-and-reversal", .run = HeartMotionChecks},
      {.name = "search-history-motion", .run = SearchHistoryMotionChecks},
      {.name = "live-queue-colour", .run = LiveQueueColourChecks},
      {.name = "visualizer-colour-modes", .run = VisualizerColourChecks},
      {.name = "glow-dpi-invariant-pixels", .run = GlowIndependentOfDpi},
      {.name = "tempo-choice-sync-and-normal", .run = TempoChoicesSynchronize},
      {.name = "transport-vector-animation", .run = TransportPathsAnimate},
      {.name = "inline-heart-cursor-immediate", .run = InlineHeartCursorAppliesImmediately},
      {.name = "tempo-hover-cursor-child-exit", .run = TempoHoverCursorSurvivesChildExit},
      {.name = "tempo-menu-layout-chevron", .run = TempoMenuLayoutAndChevron},
      {.name = "tempo-icon-normal-transition", .run = TempoIconsReturnToNormal},
      {.name = "page-entrance-reference", .run = PageEntranceMatchesReference}};
  return cases;
}
}  // namespace vw::tests
