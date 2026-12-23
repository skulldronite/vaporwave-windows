// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "core/App.h"
#include "core/ExportJobs.h"
#include "library/TagReader.h"
#include "ui/AnimatedNumber.h"
#include "ui/Controls.h"
#include "ui/ExportProgressStrip.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <chrono>
#include <cstddef>
#include <thread>
#include <vector>

namespace vw::tests {
namespace {
using namespace cr;
struct Session {
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;
  ComApartment apartment{COINIT_APARTMENTTHREADED};
  Controller controller;
  Window window;
  Session() {
    Check(apartment.ok(), "control apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "control window");
    Animator::I().setFrameTime(NowMs());
  }
  ~Session() {
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    SetController(nullptr);
    Animator::I().setFrameTime(NowMs());
  }
};
std::vector<unsigned char> Render(Session& s, Widget& widget) {
  auto* dc = s.window.gfx().dc();
  ComPtr<ID2D1Bitmap1> target, read;
  auto const size = D2D1::SizeU(80, 30);
  auto const format = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
  auto const props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format, 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(size, nullptr, 0, props, &target)), "number target");
  dc->SetTarget(target.Get());
  dc->SetDpi(96, 96);
  dc->SetTransform(D2D1::Matrix3x2F::Identity());
  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0, 0, 0, 0));
  Painter painter(dc, &s.window.text());
  widget.paint(painter);
  Check(SUCCEEDED(dc->EndDraw()), "number frame");
  dc->SetTarget(nullptr);
  auto const cpu = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format, 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(size, nullptr, 0, cpu, &read)), "number readback");
  Check(SUCCEEDED(read->CopyFromBitmap(nullptr, target.Get(), nullptr)), "number copy");
  D2D1_MAPPED_RECT map{};
  Check(SUCCEEDED(read->Map(D2D1_MAP_OPTIONS_READ, &map)), "number map");
  std::vector<unsigned char> pixels;
  for (UINT y = 0; y < size.height; ++y)
    pixels.insert(pixels.end(), map.bits + static_cast<size_t>(y * map.pitch),
                  map.bits + static_cast<size_t>(y * map.pitch) + static_cast<ptrdiff_t>(80 * 4));
  read->Unmap();
  return pixels;
}
}  // namespace
void SteppedControlAnimationChecks() {
  Session session;
  auto const slider = std::make_shared<Slider>();
  session.window.setRoot(slider);
  slider->arrange({.w = 200, .h = 24});
  slider->animateSteps = true;
  slider->step = .05f;
  slider->setValue(.5f);
  slider->key({.vk = VK_RIGHT});
  slider->key({.vk = VK_RIGHT});
  Near(slider->value(), .6, 1e-5);
  Check(slider->displayedValue() < .6f, "repeated keys advance target while thumb follows");
  Animator::I().setFrameTime(NowMs() + 180);
  Near(slider->displayedValue(), .6, 1e-5);
  Animator::I().setFrameTime(NowMs());
  slider->pointer({.type = PointerEvent::Down, .pos = {.x = 160, .y = 12}, .button = 1});
  Near(slider->value(), .8, 1e-5);
  Check(slider->displayedValue() < .8f, "pressed stepped control animates");
  slider->pointer({.type = PointerEvent::Move, .pos = {.x = 180, .y = 12}});
  Near(slider->value(), .9, 1e-5);
  Check(slider->displayedValue() < .9f, "dragging retains smooth display motion");
  slider->pointer({.type = PointerEvent::Up, .pos = {.x = 180, .y = 12}, .button = 1});
  Animator::I().setFrameTime(NowMs() + 180);
  Near(slider->displayedValue(), .9, 1e-5);
}
void NumberSignAnimationChecks() {
  Session session;
  TextStyle style;
  style.size = 12;
  style.weight = 650;
  style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  auto const number = std::make_shared<AnimatedNumber>(style);
  session.window.setRoot(number);
  number->arrange({.w = 80, .h = 30});
  number->setNumberText(L"0.5", true);
  auto const plain = Render(session, *number);
  Label original(L"0.5", style);
  original.arrange({.w = 80, .h = 30});
  Check(Render(session, original) == plain, "EQ retains native font and spacing");
  number->setNumberText(L"+0.5", true);
  auto const positive = Render(session, *number);
  Check(positive != plain, "sign updates immediately");
  Animator::I().setFrameTime(NowMs() + 90);
  Check(Render(session, *number) == positive, "sign has no delayed animation");
  for (size_t y = 0; y < 30; ++y)
    for (size_t x = 30; x < 80; ++x)
      for (size_t c = 0; c < 4; ++c)
        Check(plain[(y * 80 + x) * 4 + c] == positive[(y * 80 + x) * 4 + c],
              "adding a sign leaves numeric pixels stationary");
  for (const auto* text : {L"-1.0", L"8.0", L"+10.0"}) {
    number->setNumberText(text, true);
    auto const immediate = Render(session, *number);
    Animator::I().setFrameTime(NowMs() + 300);
    Check(Render(session, *number) == immediate, "digits update without an animation");
  }
  auto const ten = Render(session, *number);
  original.setTextNoLayout(L"10.0");
  auto const nativeTen = Render(session, original);
  for (size_t y = 0; y < 30; ++y)
    for (size_t x = 28; x < 80; ++x)
      for (size_t c = 0; c < 4; ++c)
        Check(ten[(y * 80 + x) * 4 + c] == nativeTen[(y * 80 + x) * 4 + c],
              "double-digit magnitudes stay centered independently of the sign");
  style.size = 14;
  style.weight = 700;
  style.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
  AnimatedNumber tempo(style);
  Label originalTempo(L"1.00x", style);
  tempo.arrange({.w = 80, .h = 30});
  originalTempo.arrange({.w = 80, .h = 30});
  tempo.setNumberText(L"1.00x");
  Check(Render(session, tempo) == Render(session, originalTempo),
        "Transformer and FX tempo retain native typography and spacing");
}
void BackgroundExportUiChecks() {
  Session session;
  Track track;
  Check(ReadTrackInfo(WriteWave("strip-source.wav", 2), track), "strip source");
  ExportOptions options;
  options.source = track;
  options.end = track.durationSec;
  options.destination = TestPath("strip-copy.flac");
  auto const strip = MakeExportProgressStrip();
  session.window.setRoot(strip);
  strip->arrange({.w = 560, .h = 52});
  auto& jobs = BackgroundExports();
  Check(jobs.start(options), "strip export starts");
  TickBackgroundExports();
  Check(strip->visible, "export becomes visible outside any modal");
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  do {
    Animator::I().setFrameTime(NowMs());
    Animator::I().tick();
    TickBackgroundExports();
    Check(session.window.gfx().begin(96), "progress frame");
    Painter painter(session.window.gfx().dc(), &session.window.text());
    strip->paint(painter);
    session.window.gfx().end();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  } while (jobs.busy() && std::chrono::steady_clock::now() < deadline);
  Check(jobs.state == cr::ExportJobs::State::Saved && strip->visible,
        "completion remains available after the worker finishes");
  Check(strip->a11y.name.find(L"Audio copy saved") != std::wstring::npos,
        "progress changes into an accessible completion message");
  Check(strip->children().back()->invokable(), "completion can be dismissed");
  strip->children().back()->invoke();
  Animator::I().setFrameTime(NowMs() + 300);
  Animator::I().tick();
  Render(session, *strip);
  Check(!strip->visible, "dismissal finishes with an animated fade");
  TickBackgroundExports();
  Check(!strip->visible, "polling does not reopen a dismissed completion");
}
}  // namespace vw::tests
