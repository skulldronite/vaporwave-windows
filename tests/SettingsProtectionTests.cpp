// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "core/App.h"
#include "library/TagReader.h"
#include "ui/ExportDialog.h"
#include "ui/SettingsInternal.h"
#include "ui/Window.h"
#include "util/Apartment.h"
#include "util/Text.h"

namespace vw::tests {
namespace {
template <class T>
T* Find(cr::Widget& widget, std::wstring_view name) {
  if (auto* found = dynamic_cast<T*>(&widget); found && widget.a11y.name == name) return found;
  for (auto const& child : widget.children())
    if (auto* found = Find<T>(*child, name)) return found;
  return nullptr;
}
struct Session {
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;
  Session() : apartment(COINIT_APARTMENTTHREADED) {
    Check(apartment.ok(), "protection settings COM apartment");
    cr::SetController(&controller);
    cr::WindowOptions options;
    options.hidden = true;
    options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "protection settings window");
  }
  ~Session() {
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    cr::SetController(nullptr);
  }
  ComApartment apartment;
  Controller controller;
  cr::Window window;
};
}  // namespace
void ProtectionSettingsUiChecks() {
  Session session;
  auto const page = std::make_shared<cr::settings_detail::SettingsPage>();
  session.window.setRoot(page);
  for (const auto* name :
       {L"Legacy Soft Limiter", L"Peak Protection", L"Normal Safety Guard", L"EQ Auto Headroom",
        L"Audio Protection Testing", L"Automatic Headroom", L"Limiter Only", L"EQ Comparison"})
    Check(Find<cr::Widget>(*page, name) == nullptr, "temporary testing controls are removed");
  auto& settings = session.controller.user.settings;
  auto const policy = vw::Settings::protection();
  Check(policy.kind == ProtectionKind::Peak && policy.normalSafety && !policy.eqHeadroom &&
            policy.enabled == 62,
        "limiter-only production defaults retain the existing protection");
  auto const fixture = TestPath("transformer-ui.wav");
  WriteBytes(fixture, MakeWave(2));
  Track track;
  Check(ReadTrackInfo(fixture, track), "read transformer fixture");
  auto const editor = std::make_shared<cr::ExportDialog>(track, nullptr);
  auto const fullSize = editor->measure({.w = 1280, .h = 800});
  editor->arrange({.w = fullSize.w, .h = fullSize.h});
  auto* start = Find<cr::TextInput>(*editor, L"Trim Start");
  auto* end = Find<cr::TextInput>(*editor, L"Trim End");
  auto* trim = Find<cr::Switch>(*editor, L"Trim Audio");
  auto* wave = Find<cr::ExportWaveform>(*editor, L"Trim Waveform");
  Check((start != nullptr) && (end != nullptr) && (trim != nullptr) && (wave != nullptr),
        "transformer trim controls available");
  trim->key({.vk = VK_SPACE});
  start->setText(L"0:00.200");
  end->setText(L"0:01.500");
  start->onSubmit(start->text());
  Near(wave->start, .2, 1e-6);
  Near(wave->end, 1.5, 1e-6);
  trim->key({.vk = VK_SPACE});
  Near(wave->start, 0, 1e-6);
  trim->key({.vk = VK_SPACE});
  Near(wave->start, .2, 1e-6);
  Near(wave->end, 1.5, 1e-6);
  auto const trimSize = editor->measure({.w = 1280, .h = 800});
  Near(fullSize.h, trimSize.h, 0);
  Near(fullSize.w, trimSize.w, 0);
  double const playhead = wave->position;
  wave->setZoom(4);
  wave->arrange({.w = 600, .h = 164});
  wave->pointer({.type = cr::PointerEvent::Down, .pos = {.x = 500, .y = 60}, .button = 2});
  wave->pointer({.type = cr::PointerEvent::Move, .pos = {.x = 0, .y = 60}});
  wave->pointer({.type = cr::PointerEvent::Up, .pos = {.x = 0, .y = 60}, .button = 2});
  Check(wave->viewStart() > 0, "right drag pans zoomed view");
  Near(wave->position, playhead, 0);
  Near(wave->start, .2, 1e-6);
  trim->key({.vk = VK_SPACE});
  auto* save = Find<cr::IconButton>(*editor, L"Save New Copy");
  Check(save != nullptr, "save copy header action");
  session.window.showPopup(editor, {.x = -1, .y = -1}, true);
  save->invoke();
  auto popups = session.window.uiaPopups();
  Check(popups.size() == 2 && popups.back()->a11y.name == L"Save a Lossless Copy",
        "unchanged save opens lossless-only choice");
  Check((Find<cr::Button>(*popups.back(), L"Save as FLAC") != nullptr) &&
            (Find<cr::Button>(*popups.back(), L"Save as WAV") != nullptr) &&
            (Find<cr::Button>(*popups.back(), L"Keep MP3") == nullptr),
        "unchanged format actions are lossless");
  auto* title = Find<cr::TextInput>(*popups.back(), L"Track Title");
  Check((title != nullptr) && title->text() == Widen(track.title),
        "save prompt suggests the metadata title");
  title->setText(L"   ");
  title->onChange(title->text());
  Find<cr::Button>(*popups.back(), L"Save as FLAC")->invoke();
  Check(session.window.uiaPopups().back() == popups.back() && session.window.focus() == title,
        "blank title stays in the prompt instead of opening a destination picker");
  title->setText(L"My Custom Title");
  title->onChange(title->text());
  Find<cr::Button>(*popups.back(), L"Cancel")->invoke();
  save->invoke();
  popups = session.window.uiaPopups();
  title = Find<cr::TextInput>(*popups.back(), L"Track Title");
  Check((title != nullptr) && title->text() == L"My Custom Title",
        "metadata title survives cancelling and reopening the format prompt");
  session.window.closePopups();
  for (int const appearance : {1, 2}) {
    settings.appearance = appearance;
    session.window.applyTheme();
    for (float const width : {800.0f, 1400.0f}) {
      page->measure({.w = width, .h = 850});
      page->arrange({.w = width, .h = 850});
      Check(session.window.gfx().begin(96), "begin protection settings frame");
      cr::Painter painter(session.window.gfx().dc(), &session.window.text());
      page->paint(painter);
      Check(SUCCEEDED(painter.dc()->Flush()), "comparison settings render in both layouts/themes");
      session.window.gfx().end();
    }
  }
}
}  // namespace vw::tests
