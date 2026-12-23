// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "ui/SyncedLyrics.h"
#include "ui/TransitionPane.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <cmath>
#include <cstddef>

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
    Check(apartment.ok(), "lyrics apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "lyrics window");
    SetPalette(BuildPalette(true, ColorKind::Custom, Rgb(0xD93A3A)));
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
void Advance(float ms) {
  Animator::I().setFrameTime(NowMs() + ms);
  Animator::I().tick();
}
std::vector<unsigned char> Render(Session& session, Widget& widget) {
  auto* dc = session.window.gfx().dc();
  ComPtr<ID2D1Bitmap1> target, read;
  auto const pixel = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
  auto const targetProps = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, pixel, 96, 96);
  auto const readProps = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, pixel, 96, 96);
  auto const size = D2D1::SizeU(420, 500);
  Check(SUCCEEDED(dc->CreateBitmap(size, nullptr, 0, targetProps, &target)), "motion target");
  Check(SUCCEEDED(dc->CreateBitmap(size, nullptr, 0, readProps, &read)), "motion readback");
  dc->SetTarget(target.Get());
  dc->SetDpi(96, 96);
  dc->SetTransform(D2D1::Matrix3x2F::Identity());
  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0, 0, 0, 0));
  Painter painter(dc, &session.window.text());
  widget.paint(painter);
  Check(SUCCEEDED(dc->EndDraw()), "motion frame renders");
  dc->SetTarget(nullptr);
  Check(SUCCEEDED(read->CopyFromBitmap(nullptr, target.Get(), nullptr)), "copy motion pixels");
  D2D1_MAPPED_RECT map{};
  Check(SUCCEEDED(read->Map(D2D1_MAP_OPTIONS_READ, &map)), "map motion pixels");
  std::vector<unsigned char> pixels;
  for (UINT y = 0; y < size.height; ++y)
    pixels.insert(
        pixels.end(), map.bits + static_cast<size_t>(y * map.pitch),
        map.bits + static_cast<size_t>(y * map.pitch) + static_cast<size_t>(size.width * 4));
  Check(SUCCEEDED(read->Unmap()), "unmap motion pixels");
  return pixels;
}
void LyricsGrowWithoutReflow() {
  Session session;
  auto const lyrics = std::make_shared<SyncedLyrics>();
  session.window.setRoot(lyrics);
  lyrics->setLines({L"First lyric", L"A longer lyric that wraps onto several lines in this panel",
                    L"Last lyric"});
  auto const size = lyrics->measure(Size{.w = 420, .h = 500});
  lyrics->arrange(Rect{.w = 420, .h = size.h});
  lyrics->setViewport(0, 500);
  float const centre = lyrics->centreFor(1);
  auto const idle = Render(session, *lyrics);
  lyrics->setActive(0);
  Check(Render(session, *lyrics) == idle, "active lyric begins at its existing size and colour");
  Advance(130);
  auto const middle = Render(session, *lyrics);
  Advance(400);
  auto const selected = Render(session, *lyrics);
  Check(middle != idle && middle != selected, "lyric grows and brightens over intermediate frames");
  size_t white = 0;
  for (size_t i = 0; i < selected.size(); i += 4) {
    Check(std::abs(static_cast<int>(selected[i]) - static_cast<int>(selected[i + 2])) <= 1,
          "synced text stays neutral despite a red theme");
    if (selected[i] > 240 && selected[i + 1] > 240 && selected[i + 2] > 240) ++white;
  }
  Check(white > 50, "active lyric is white in dark mode");
  Animator::I().setFrameTime(NowMs());
  lyrics->setActive(1);
  Advance(130);
  auto const next = Render(session, *lyrics);
  Check(next != selected, "old and new active lines transition together");
  Near(lyrics->centreFor(1), centre, 1e-5);
  Near(lyrics->measure(Size{.w = 420, .h = 500}).h, size.h, 1e-5);
  Advance(400);
  auto const beforeHover = Render(session, *lyrics);
  auto const row = lyrics->children()[1];
  Animator::I().setFrameTime(NowMs());
  row->hover(true);
  Advance(70);
  auto const hoverMiddle = Render(session, *lyrics);
  Advance(300);
  Check(hoverMiddle != beforeHover && hoverMiddle != Render(session, *lyrics),
        "hover highlight animates");
  int sought = -1;
  lyrics->onSeek = [&](int index) { sought = index; };
  row->invoke();
  Check(sought == 1, "animated wrapped lyric still seeks to its own line");
  lyrics->setViewport(900, 80);
  lyrics->setViewport(0, 500);
  Near(lyrics->centreFor(1), centre, 1e-5);
}
class Solid final : public Widget {
 public:
  explicit Solid(Color color) : m_color(color) {}
  void paint(Painter& painter) override { painter.fillRect(localBounds(), m_color); }

 private:
  Color m_color;
};
void PaneSwitchesProgressively() {
  Session session;
  auto const pane = std::make_shared<TransitionPane>();
  auto const queue = std::make_shared<Solid>(Rgb(0x305080));
  auto const synced = std::make_shared<Solid>(Rgb(0x805030));
  auto const plain = std::make_shared<Solid>(Rgb(0x308050));
  pane->add(queue);
  pane->add(synced);
  pane->add(plain);
  session.window.setRoot(pane);
  pane->arrange(Rect{.w = 420, .h = 500});
  synced->visible = plain->visible = false;
  pane->selectBody(queue.get());
  auto const initial = Render(session, *pane);
  queue->visible = false;
  synced->visible = true;
  pane->selectBody(synced.get());
  Check(Render(session, *pane) == initial, "tab switch preserves outgoing frame initially");
  Check(pane->hitTest(Point{.x = 100, .y = 100}) == synced.get(),
        "only incoming tab accepts input");
  Advance(100);
  auto const middle = Render(session, *pane);
  Advance(400);
  auto const final = Render(session, *pane);
  Check(middle != initial && middle != final, "queue to synced lyrics has intermediate frames");
  pane->selectBody(synced.get());
  Check(Render(session, *pane) == final, "refreshing same lyrics body does not restart animation");
  synced->visible = false;
  plain->visible = true;
  Animator::I().setFrameTime(NowMs());
  pane->selectBody(plain.get());
  Advance(100);
  Check(Render(session, *pane) != final, "unsynced lyrics also transition");
  plain->visible = false;
  queue->visible = true;
  Animator::I().setFrameTime(NowMs());
  pane->selectBody(queue.get());
  Advance(400);
  Check(Render(session, *pane) == initial, "rapid tab reversal settles on queue cleanly");
}
}  // namespace
std::span<const Case> LyricMotionCases() {
  static const Case cases[] = {
      {.name = "synced-lyrics-grow-without-reflow", .run = LyricsGrowWithoutReflow},
      {.name = "queue-synced-plain-transitions", .run = PaneSwitchesProgressively}};
  return cases;
}
}  // namespace vw::tests
