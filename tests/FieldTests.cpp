// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "core/App.h"
#include "core/TrackRecovery.h"
#include "json/json.hpp"
#include "library/TagReader.h"
#include "ui/AccentRoles.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "ui/CardShuffle.h"
#include "ui/EmptyState.h"
#include "ui/PanelDestination.h"
#include "ui/PlaybackFxButton.h"
#include "ui/QueueRowControls.h"
#include "ui/RowCache.h"
#include "ui/Scroll.h"
#include "ui/SelectableText.h"
#include "ui/SettingsInternal.h"
#include "ui/TextInput.h"
#include "ui/TrackActions.h"
#include "ui/TrackDetails.h"
#include "ui/TrackList.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>

namespace vw::tests {
namespace {
using namespace cr;
class Session {
 public:
  Session() : apartment(COINIT_APARTMENTTHREADED) {
    Check(apartment.ok(), "field test apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "field test window");
  }
  ~Session() {
    Animator::I().setFrameTime(time);
    if (IsWindow(window.hwnd())) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  double const time = FrameTimeMs();
  ComApartment apartment;
  Controller controller;
  Window window;
};
Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  for (auto const& child : root.children())
    if (auto* found = Named(*child, name)) return found;
  return nullptr;
}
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
    pixels.insert(pixels.end(), map.bits + y * map.pitch,
                  map.bits + y * map.pitch + size.width * 4);
  Check(SUCCEEDED(read->Unmap()), "unmap rendered pixels");
  return pixels;
}

std::vector<unsigned char> Render(Session& session, Widget& button, UINT width = 400,
                                  UINT height = 80) {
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

void PastedColourAndSliderDefaults() {
  Session session;
  session.controller.user.settings.appearance = 2;
  session.window.applyTheme();
  auto page = std::make_shared<settings_detail::SettingsPage>();
  session.window.setRoot(page);
  auto* hex = dynamic_cast<TextInput*>(Named(*page, L"Colour as hex"));
  Check(hex != nullptr, "hex field exists");
  hex->setText(L"  #7b9C8a\r\n");
  hex->onChange(hex->text());
  auto& settings = session.controller.user.settings;
  Color const pasted = Rgb(0x7B9C8A);
  Near(settings.customRgb[1][0], pasted.r, 1e-6);
  Near(settings.customRgb[1][1], pasted.g, 1e-6);
  Near(settings.customRgb[1][2], pasted.b, 1e-6);
  Color const adapted = ControlAccent(pasted);
  Near(Pal().primary.r, adapted.r, 1e-6);
  Near(Pal().primary.g, adapted.g, 1e-6);
  Near(Pal().primary.b, adapted.b, 1e-6);
  hex->onChange(L"#GGGGGG");
  Near(settings.customRgb[1][0], pasted.r, 1e-6);
  hex->onChange(L"123");
  Near(settings.customRgb[1][0], pasted.r, 1e-6);
  ColorPicker* picker = nullptr;
  auto find = [&](auto&& self, Widget& widget) -> void {
    if (auto* candidate = dynamic_cast<ColorPicker*>(&widget); candidate && !picker)
      picker = candidate;
    for (auto const& child : widget.children())
      self(self, *child);
  };
  find(find, *page);
  Check(picker != nullptr, "existing hue slider remains available");
  picker->arrange(Rect{.w = 300, .h = 30});
  picker->pointer(PointerEvent{.type = PointerEvent::Down, .pos = {100, 15}, .button = 1});
  picker->pointer(PointerEvent{.type = PointerEvent::Up, .pos = {100, 15}, .button = 1});
  float hue = 0, saturation = 0, brightness = 0;
  ToHsv(Color{settings.customRgb[1][0], settings.customRgb[1][1], settings.customRgb[1][2]}, hue,
        saturation, brightness);
  Near(saturation, ColorPicker::kSat, 1e-5);
  Near(brightness, ColorPicker::kVal, 1e-5);
  Check(hex->text().starts_with(L"#") && hex->text().size() == 7,
        "touching hue slider replaces pasted text with its generated hex");
  Slider* saturationControl = nullptr;
  Slider* brightnessControl = nullptr;
  auto findCalibration = [&](auto&& self, Widget& widget) -> void {
    if (auto* slider = dynamic_cast<Slider*>(&widget)) {
      if (slider->a11y.name == L"Saturation") saturationControl = slider;
      if (slider->a11y.name == L"Brightness") brightnessControl = slider;
    }
    for (auto const& child : widget.children())
      self(self, *child);
  };
  findCalibration(findCalibration, *page);
  Check(!saturationControl && !brightnessControl, "temporary calibration controls are removed");
  Near(ColorPicker::kSat, 0.80, 1e-6);
  for (auto const [x, expected] : {std::pair{13.0f, 0.0f}, std::pair{287.0f, 330.0f}}) {
    picker->pointer({.type = PointerEvent::Down, .pos = {x, 15}, .button = 1});
    picker->pointer({.type = PointerEvent::Up, .pos = {x, 15}, .button = 1});
    ToHsv(Color{settings.customRgb[1][0], settings.customRgb[1][1], settings.customRgb[1][2]}, hue,
          saturation, brightness);
    Near(hue, expected, 0.001);
    Near(saturation, 0.80, 1e-5);
    Near(brightness, 0.85, 1e-5);
  }
  for (bool dark : {false, true})
    for (uint32_t rgb : {0x000000u, 0xFFFFFFu, 0x808080u, 0xFFFF00u, 0x001122u, 0xEEE0D0u}) {
      Palette const palette = BuildPalette(dark, ColorKind::Custom, Rgb(rgb));
      Check(ContrastRatio(palette.primary, palette.highest) >= 2.99f,
            "extreme pasted colours produce visible accents");
      Check(ContrastRatio(palette.primary, palette.onPrimary) >= 4.49f,
            "button foreground remains readable");
      Check(palette.onPrimary.r == 1 && palette.onPrimary.g == 1 && palette.onPrimary.b == 1,
            "every custom hue consistently uses white controls");
    }
  for (auto kind : {ColorKind::Default, ColorKind::NeonPink, ColorKind::Custom})
    for (bool dark : {false, true}) {
      Palette const palette = BuildPalette(dark, kind, Rgb(0xD94C4C));
      Check(ContrastRatio(palette.primary, palette.onPrimary) >= 4.5f,
            "all theme choices keep white controls readable");
      Check(palette.onPrimary.r == 1 && palette.onPrimary.g == 1 && palette.onPrimary.b == 1,
            "all theme choices use white controls");
    }
  for (bool dark : {false, true}) {
    auto const reference = BuildPalette(dark, ColorKind::Default, Rgb(0));
    for (auto kind : {ColorKind::Default, ColorKind::NeonPink, ColorKind::Custom}) {
      auto const palette = BuildPalette(dark, kind, Rgb(0xD94C4C));
      for (Color surface :
           {palette.bg, palette.surface, palette.container, palette.high, palette.highest}) {
        Near(surface.r, surface.g, 0);
        Near(surface.g, surface.b, 0);
      }
      Near(palette.bg.r, reference.bg.r, 0);
      Near(palette.highest.r, reference.highest.r, 0);
      if (kind != ColorKind::Custom) {
        auto const other = BuildPalette(dark, kind, Rgb(0xFFFFFF));
        Near(palette.primary.r, other.primary.r, 0);
        Near(palette.primary.g, other.primary.g, 0);
        Near(palette.primary.b, other.primary.b, 0);
        for (Color fill : {palette.primary, palette.secondary, palette.tertiary})
          Check(ContrastRatio(fill, palette.onPrimary) >= 4.5f,
                "curated fills retain readable white controls");
      }
    }
  }
}

void TextScrollsWithField() {
  Session session;
  auto scroll = std::make_shared<ScrollView>();
  auto column = std::make_shared<Stack>(true);
  auto input = std::make_shared<TextInput>();
  input->searchIcon = false;
  input->setText(L"#7B9C8A");
  auto space = std::make_shared<Widget>();
  space->height = 500;
  column->add(input);
  column->add(space);
  scroll->setContent(column);
  session.window.setRoot(scroll);
  scroll->arrange(Rect{.w = 400, .h = 130});
  auto const before = Render(session, *scroll, 400, 130);
  input->focusChanged(true);
  scroll->scrollTo(90, true);
  Animator::I().setFrameTime(NowMs() + 25);
  Check(before != Render(session, *scroll, 400, 130), "text and field move in the scrolling frame");
  scroll->scrollTo(90, false);
  auto const outside = Render(session, *scroll, 400, 130);
  for (size_t y = 0; y < 130; ++y)
    for (size_t x = 0; x < 380; ++x)
      Check(outside[(y * 400 + x) * 4 + 3] == 0,
            "offscreen text and grey editor background do not escape the viewport");
  scroll->scrollTo(0, false);
  Check(input->text() == L"#7B9C8A", "scrolling preserves the stored text");
}

void SearchOutlineFollowsFocus() {
  Session session;
  auto input = std::make_shared<TextInput>(L"Search songs, artists or albums");
  input->searchStyle = true;
  session.window.setRoot(input);
  input->arrange(Rect{.w = 400, .h = 32});
  auto const rest = Render(session, *input, 400, 32);
  input->focusChanged(true);
  double const start = NowMs();
  Animator::I().setFrameTime(start + 80);
  auto const first = Render(session, *input, 400, 32);
  Animator::I().setFrameTime(start + 180);
  Check(first != Render(session, *input, 400, 32), "focus outline grows over multiple frames");
  Animator::I().setFrameTime(start + 400);
  auto const focused = Render(session, *input, 400, 32);
  input->focusChanged(true);
  Check(Render(session, *input, 400, 32) == focused,
        "reaffirming search focus does not replay the highlight");
  input->focusChanged(false);
  double const blur = NowMs();
  Animator::I().setFrameTime(blur + 100);
  auto const retreat = Render(session, *input, 400, 32);
  Check(retreat != focused && retreat != rest, "blur retracts the outline progressively");
  Animator::I().setFrameTime(blur + 500);
  Check(Render(session, *input, 400, 32) == rest, "blur restores resting search appearance");
}

class Deck : public Widget {
 public:
  void paint(Painter& p) override {
    DrawCardShuffle(p, Point{40, 40}, 32, progress, CardSuit::Heart, CardSuit::Club);
  }
  float progress = 1;
};
void DeckFollowsTheme() {
  Session session;
  Deck deck;
  deck.arrange(Rect{.w = 80, .h = 80});
  SetPalette(BuildPalette(false, ColorKind::Custom, Rgb(0xD94C4C)));
  auto const red = Render(session, deck, 80, 80);
  SetPalette(BuildPalette(false, ColorKind::Custom, Rgb(0x4C7DD9)));
  auto const blue = Render(session, deck, 80, 80);
  Check(red == blue, "light card decoration is independent of the accent");
  size_t whiteFaces = 0;
  for (size_t i = 0; i < red.size(); i += 4)
    if (red[i] > 210 && red[i + 1] > 210 && red[i + 2] > 210 && blue[i] > 210 &&
        blue[i + 1] > 210 && blue[i + 2] > 210)
      ++whiteFaces;
  Check(whiteFaces > 100, "the card faces stay white across themes");
  SetPalette(BuildPalette(true, ColorKind::Custom, Rgb(0x4C7DD9)));
  auto const dark = Render(session, deck, 80, 80);
  SetPalette(BuildPalette(true, ColorKind::Custom, Rgb(0xD94C4C)));
  Check(Render(session, deck, 80, 80) == dark, "dark card decoration is independent of the accent");
  SetPalette(BuildPalette(true, ColorKind::Custom, Rgb(0x4C7DD9)));
  size_t darkWhiteFaces = 0;
  for (size_t i = 0; i < dark.size(); i += 4)
    if (dark[i] > 210 && dark[i + 1] > 210 && dark[i + 2] > 210) ++darkWhiteFaces;
  Check(dark != blue && darkWhiteFaces < whiteFaces / 2,
        "dark theme changes card surfaces without replacing the deal design");
  SetPalette(BuildPalette(false, ColorKind::Custom, Rgb(0x4C7DD9)));
  Check(Render(session, deck, 80, 80) == blue, "light theme restores exact original surfaces");
  deck.progress = 0.55f;
  auto const mid = Render(session, deck, 80, 80);
  Check(mid != blue, "approved deal animation remains");
  SetPalette(BuildPalette(false, ColorKind::Custom, Rgb(0x208060)));
  Check(mid == Render(session, deck, 80, 80), "moving deck also keeps its neutral decoration");
}

void TextGlyphsStayStable() {
  Session session;
  // Exercise a real edit session: initialize EDIT with a visible, non-activated owner.
  ShowWindow(session.window.hwnd(), SW_SHOWNOACTIVATE);
  Palette palette = BuildPalette(true, ColorKind::Default, {});
  palette.highest = palette.high;
  SetPalette(palette);
  auto input = std::make_shared<TextInput>();
  input->searchIcon = false;
  input->setText(L"22 #7B9C8A stable glyphs");
  session.window.setRoot(input);
  input->arrange({.w = 240, .h = 40});
  bool topLevelEditor = false;
  EnumThreadWindows(
      GetCurrentThreadId(),
      [](HWND native, LPARAM context) -> BOOL {
        wchar_t name[64]{};
        GetClassNameW(native, name, 64);
        if (std::wstring_view(name) == L"VaporwaveEditHost")
          *reinterpret_cast<bool*>(context) = true;
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&topLevelEditor));
  Check(!topLevelEditor, "native text input does not join the top-level animation group");
  input->focusChanged(true);
  input->caretToEnd();
  Render(session, *input, 240, 40);
  input->focusChanged(false);
  Animator::I().setFrameTime(NowMs() + 500);
  auto const before = Render(session, *input, 240, 40);
  input->focusChanged(true);
  Animator::I().setFrameTime(NowMs() + 500);
  auto const focused = Render(session, *input, 240, 40);
  size_t ink = 0;
  // The caret is at the end, beyond this crop. Compare glyphs, not blinking caret pixels.
  for (size_t y = 12; y < 28; ++y)
    for (size_t x = 20; x < 100; ++x)
      if (before[(y * 240 + x) * 4] > 180) ++ink;
  Check(ink > 50, "native text is present in the composited field: " + std::to_string(ink));
  for (size_t y = 12; y < 28; ++y)
    for (size_t x = 20; x < 100; ++x) {
      size_t const offset = (y * 240 + x) * 4;
      for (size_t c = 0; c < 4; ++c)
        Check(before[offset + c] == focused[offset + c], "focused glyph pixels match resting text");
    }
}

void ControlBackspaceDeletesWord() {
  Session session;
  auto input = std::make_shared<TextInput>();
  session.window.setRoot(input);
  input->arrange({.w = 400, .h = 40});
  input->focusChanged(true);
  HWND edit = nullptr;
  EnumChildWindows(
      session.window.hwnd(),
      [](HWND child, LPARAM context) -> BOOL {
        wchar_t name[32]{};
        GetClassNameW(child, name, 32);
        if (std::wstring_view(name) == L"Edit") *reinterpret_cast<HWND*>(context) = child;
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&edit));
  Check(edit != nullptr, "native field exists for word deletion");
  struct KeyboardRestore {
    BYTE original[256]{};
    KeyboardRestore() { GetKeyboardState(original); }
    ~KeyboardRestore() { SetKeyboardState(original); }
  } restore;
  BYTE keys[256]{};
  keys[VK_CONTROL] = keys[VK_LCONTROL] = 0x80;
  Check(SetKeyboardState(keys) != FALSE, "set thread-local Ctrl state");
  auto removeWord = [&] {
    SendMessageW(edit, WM_KEYDOWN, VK_BACK, 1);
    SendMessageW(edit, WM_CHAR, 0x7F, 1);
  };
  input->setText(L"alpha beta");
  SendMessageW(edit, EM_SETSEL, 10, 10);
  removeWord();
  Check(input->text() == L"alpha ", "Ctrl+Backspace removes previous word without DEL");
  SendMessageW(edit, WM_UNDO, 0, 0);
  Check(input->text() == L"alpha beta", "word deletion is undoable");
  SendMessageW(edit, EM_SETSEL, 8, 8);
  removeWord();
  Check(input->text() == L"alpha ta", "word deletion preserves text after the caret");
  input->setText(L"alpha beta");
  SendMessageW(edit, EM_SETSEL, 6, 10);
  removeWord();
  Check(input->text() == L"alpha ", "word deletion removes an existing selection");
  SendMessageW(edit, EM_SETSEL, 0, 0);
  removeWord();
  Check(input->text() == L"alpha ", "word deletion at the start preserves text");
  SendMessageW(edit, EM_SETSEL, 6, 6);
  removeWord();
  Check(input->text().empty(), "repeated word deletion removes trailing space and prior word");
}

void SearchGlyphEntryAndRemoval() {
  Session session;
  auto input = std::make_shared<TextInput>();
  input->searchStyle = true;
  session.window.setRoot(input);
  input->arrange({.w = 400, .h = 32});
  input->focusChanged(true);
  HWND edit = nullptr;
  EnumChildWindows(
      session.window.hwnd(),
      [](HWND child, LPARAM context) -> BOOL {
        wchar_t name[32]{};
        GetClassNameW(child, name, 32);
        if (std::wstring_view(name) == L"Edit") *reinterpret_cast<HWND*>(context) = child;
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&edit));
  Check(edit != nullptr, "search edit exists");
  input->setText(L"devil eye");
  SendMessageW(edit, EM_SETSEL, 9, 9);
  Animator::I().setFrameTime(NowMs() + 500);
  Render(session, *input, 400, 32);
  for (WPARAM character : {WPARAM{L's'}, WPARAM{VK_BACK}}) {
    SendMessageW(edit, WM_CHAR, character, 1);
    double const start = NowMs();
    Animator::I().setFrameTime(start);
    Render(session, *input, 400, 32);  // Start the new local glyph wipe.
    Animator::I().setFrameTime(start + 35);
    auto const during = Render(session, *input, 400, 32);
    Animator::I().setFrameTime(start + 160);
    auto const settled = Render(session, *input, 400, 32);
    size_t changed = 0;
    // Only the final character: exclude chrome, caret blink and unchanged prefix.
    for (size_t y = 7; y < 26; ++y)
      for (size_t x = 90; x < 120; ++x)
        if (during[(y * 400 + x) * 4] != settled[(y * 400 + x) * 4]) ++changed;
    Check(changed > 0, "both character entry and Backspace pass through visible glyph frames");
  }
  Check(input->text() == L"devil eye", "presentation does not delay the actual edit");
}

void FractionalTextMotion() {
  Session session;
  class MovingText : public Widget {
   public:
    float offset = 0;
    bool cached = false;
    RowCache cache;
    void paint(Painter& painter) override {
      auto draw = [](Painter& p) {
        TextStyle style;
        style.size = 18;
        auto text = p.text().layout(L"Smooth moving text", style, 240);
        p.drawText(text.Get(), {0, 0}, Rgb(0xFFFFFF));
      };
      painter.save();
      painter.translate(12, 10 + offset);
      if (cached)
        cache.paint(painter, {.w = 240, .h = 50}, true, draw);
      else
        draw(painter);
      painter.restore();
    }
  };
  auto text = std::make_shared<MovingText>();
  session.window.setRoot(text);
  auto centroid = [](auto const& pixels) {
    double sum = 0, weight = 0;
    for (size_t y = 0; y < 80; ++y)
      for (size_t x = 0; x < 300; ++x) {
        double const alpha = pixels[(y * 300 + x) * 4 + 3];
        sum += static_cast<double>(y) * alpha;
        weight += alpha;
      }
    Check(weight > 100, "moving text has visible glyphs");
    return sum / weight;
  };
  for (bool cached : {false, true}) {
    text->cached = cached;
    text->offset = 0;
    Render(session, *text, 300, 80);
    double const start = centroid(Render(session, *text, 300, 80));
    double previous = start;
    for (float offset : {0.25f, 0.5f, 0.75f}) {
      text->offset = offset;
      double const next = centroid(Render(session, *text, 300, 80));
      Check(next - previous > 0.08 && next - previous < 0.45,
            std::string(cached ? "cached" : "live") +
                " fractional text step: " + std::to_string(next - previous));
      previous = next;
    }
    Near(previous - start, 0.75, 0.18);
  }
}

void SearchFilteringTracksIdentity() {
  Session session;
  std::vector<Track> tracks;
  for (auto const* title : {"2 Alpha", "22 Beta", "23 Gamma"}) {
    Track track;
    track.title = title;
    track.path = std::string("C:\\Synthetic\\") + title + ".wav";
    FinalizeTrack(track);
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
  auto page = MakeSearchPage();
  session.window.setRoot(page);
  page->setFilter(L"2");
  page->arrange({.w = 1100, .h = 500});
  auto* list = dynamic_cast<TrackList*>(Named(*page, L"Search results"));
  Check(list && list->indices().size() == 3, "search initially contains all three matches");
  auto* items = dynamic_cast<VirtualItems*>(list->children().front().get());
  Check(items != nullptr, "search keeps its virtualized rows");
  Render(session, *list, 1100, 400);
  auto* retained = items->realized(1);
  float const originalY = retained->bounds().y;
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"22");
  page->arrange({.w = 1100, .h = 500});
  Check(list->indices().size() == 1 && items->realized(0) == retained,
        "filter immediately updates data and retains the matching track widget");
  Animator::I().setFrameTime(NowMs() + 70);
  Render(session, *list, 1100, 400);
  Check(retained->bounds().y > 4 && retained->bounds().y < originalY,
        "surviving track moves through an intermediate position");
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"223");
  page->arrange({.w = 1100, .h = 500});
  Check(list->indices().empty() && items->children().empty(),
        "departing tracks are immediately removed from input and accessibility children");
  Animator::I().setFrameTime(NowMs() + 35);
  auto const departing = Render(session, *list, 1100, 400);
  Check(std::ranges::any_of(departing, [](auto byte) { return byte != 0; }),
        "last matching track remains visible during its exit");
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"22");
  page->arrange({.w = 1100, .h = 500});
  Check(items->realized(0) == retained,
        "rapid reversal revives the departing track without duplicates");
  page->setFilter(L"223");
  page->arrange({.w = 1100, .h = 500});
  double const start = NowMs();
  Animator::I().setFrameTime(start + 100);
  auto const entering = Render(session, *page, 1100, 500);
  Animator::I().setFrameTime(start + 200);
  auto const middle = Render(session, *page, 1100, 500);
  Animator::I().setFrameTime(start + 400);
  auto const empty = Render(session, *page, 1100, 500);
  Check(entering != middle && middle != empty, "empty message and magnifier enter progressively");
  auto const blankList = Render(session, *list, 1100, 400);
  Check(std::ranges::all_of(blankList, [](auto byte) { return byte == 0; }),
        "departed rows are retired after the exit");
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"2");
  page->arrange({.w = 1100, .h = 500});
  Check(list->indices().size() == 3 && items->children().size() == 3,
        "matches return immediately when the query is corrected");
  Animator::I().setFrameTime(NowMs() + 60);
  auto const returning = Render(session, *page, 1100, 500);
  Animator::I().setFrameTime(NowMs() + 400);
  Check(returning != Render(session, *page, 1100, 500),
        "returning matches and empty-state exit animate");
}

void SearchSortScrollsSmoothly() {
  Session session;
  std::vector<Track> tracks;
  for (int i = 0; i < 100; ++i) {
    Track track;
    track.path = "C:\\Synthetic\\search-" + std::to_string(i) + ".wav";
    track.title = "Song " + std::to_string(i);
    FinalizeTrack(track);
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
  auto page = MakeSearchPage();
  session.window.setRoot(page);
  page->setFilter(L"Song");
  page->arrange({.w = 1100, .h = 500});
  auto* list = dynamic_cast<TrackList*>(Named(*page, L"Search results"));
  Check(list != nullptr, "search result list exists");
  list->scrollTo(900, false);
  auto* direction = Named(*page, L"A to Z");
  Check(direction != nullptr, "search sort direction exists");
  direction->invoke();
  Near(list->offset(), 900, 0.01);
  Animator::I().setFrameTime(NowMs() + 25);
  Render(session, *list, 1100, 400);
  Check(list->offset() > 0 && list->offset() < 900, "search sorting animates toward the top");
}
void ArtworkRotationMatchesPixels() {
  Session session;
  session.window.setRoot(std::make_shared<Widget>());
  DecodedImage original;
  original.width = original.height = 4;
  original.bgra.resize(64);
  for (size_t pixel = 0; pixel < 16; ++pixel) {
    original.bgra[pixel * 4] = static_cast<uint8_t>(pixel * 12);
    original.bgra[pixel * 4 + 1] = static_cast<uint8_t>(255 - pixel * 12);
    original.bgra[pixel * 4 + 3] = 255;
  }
  auto path = TestPath("rotation.png");
  Check(SaveSquarePng(original, 0, 0, 4, path), "rotation fixture saves");
  auto baseline = DecodeImageFile(path.c_str(), 2048);
  Check(baseline.ok(), "rotation fixture decodes");
  for (unsigned quarterTurns : {1u, 2u, 4u}) {
    DecodedImage result;
    art_detail::ShowImageCropper(
        path.wstring(),
        [&](const DecodedImage& image, float, float, float) {
          result = image;
          session.window.closePopups();
        },
        [&] { session.window.closePopups(); });
    auto* card = session.window.uiaPopups().back();
    Check(card->shareModalBackdrop, "cropper retains the editor backdrop");
    if (quarterTurns == 2)
      Named(*card, L"Rotate 180 degrees")->invoke();
    else
      for (unsigned i = 0; i < quarterTurns; ++i)
        Named(*card, L"Rotate 90 degrees")->invoke();
    Named(*card, L"Use Image")->invoke();
    Check(result.ok(), "rotated pixels reach the save callback");
    size_t const sourcePixel = quarterTurns == 1
                                   ? static_cast<size_t>(baseline.height - 1) * baseline.width
                               : quarterTurns == 2 ? baseline.bgra.size() / 4 - 1
                                                   : 0;
    for (size_t channel = 0; channel < 4; ++channel)
      Check(result.bgra[channel] == baseline.bgra[sourcePixel * 4 + channel],
            "saved image orientation matches rotation controls");
  }
}
void RecycleGeneratedFixture() {
  Session session;
  auto const path = WriteWave("recycle-generated-fixture.wav");
  auto const retained = WriteWave("retained-recycle-neighbour.wav");
  bool const recycled = MoveTrackFileToRecycleBin(path.wstring());
  Check(std::filesystem::exists(path) != recycled,
        "recycling removes the fixture or safely retains it when Windows refuses recycling");
  Check(std::filesystem::exists(retained), "neighbouring file is untouched");
  Check(!MoveTrackFileToRecycleBin(retained.parent_path().wstring()), "directories are rejected");
  Check(std::filesystem::exists(retained), "rejected directory operation preserves contents");
  Check(!MoveTrackFileToRecycleBin((path.parent_path() / L"missing-recycle-fixture.wav").wstring()),
        "missing file reports failure");
}

void LegacyNetworkRecovery() {
  Session session;
  namespace fs = std::filesystem;
  auto const path = WriteWave("network-recovery-generated.wav");
  std::ifstream before(path, std::ios::binary);
  std::string const expected((std::istreambuf_iterator<char>(before)), {});
  before.close();
  auto seedLegacyCopy = [](const fs::path& original, const std::string& id) {
    auto const folder = TestPath("track-recovery") / fs::path(id);
    fs::create_directories(folder);
    auto const payload = folder / original.filename();
    fs::copy_file(original, payload);
    std::wstring backup = payload.wstring(), recycledPath;
    bool const recycled = RecycleLocalTrack(backup, &recycledPath);
    if (recycled) backup = recycledPath;
    WriteText(folder / L"record.json", nlohmann::json{{"version", 1},
                                                      {"id", id},
                                                      {"original", PathToUtf8(original)},
                                                      {"backup", PathToUtf8(fs::path(backup))},
                                                      {"recycled", recycled},
                                                      {"restored", false}}
                                           .dump());
    fs::remove(original);  // Generated legacy source fixture only.
  };
  seedLegacyCopy(path, "{11111111-1111-1111-1111-111111111111}");
  auto entries = ListTrackRecovery();
  auto entry = std::ranges::find_if(
      entries, [&](auto const& candidate) { return fs::path(candidate.original) == path; });
  Check(entry != entries.end(), "original path and local recovery location persist");
  Check(fs::exists(entry->backup), "verified copy survives in the Recycle Bin or local fallback");
  if (!entry->recycled)
    Check(fs::path(entry->backup).parent_path().filename() == fs::path(entry->id),
          "unavailable recycling retains the unique local recovery folder");
  auto const id = entry->id;
  auto const backup = entry->backup;
  WriteWave("network-recovery-generated.wav");
  Check(!RestoreDeletedTrack(id).ok, "restore refuses an existing destination");
  Check(fs::exists(path) && fs::exists(backup), "conflict preserves both files");
  fs::remove(path);  // Generated conflict fixture only.
  auto result = RestoreDeletedTrack(id);
  Check(result.ok && fs::exists(path), "restore returns file to its original path");
  std::ifstream after(path, std::ios::binary);
  std::string const actual((std::istreambuf_iterator<char>(after)), {});
  Check(actual == expected, "restored bytes exactly match the original");
  after.close();
  Check(!RestoreDeletedTrack(id).ok, "completed record cannot be restored twice");
  Check(!RestoreDeletedTrack("../outside").ok, "recovery IDs cannot escape their root");
  Check(!PermanentlyDeleteNetworkTrack(path.wstring()).ok && fs::exists(path),
        "permanent network deletion refuses local files");
  auto const folder = TestPath("offline-recovery-folder");
  auto const hidden = TestPath("offline-recovery-folder-away");
  fs::create_directories(folder);
  auto const offline = folder / L"offline.wav";
  fs::copy_file(path, offline);
  seedLegacyCopy(offline, "{22222222-2222-2222-2222-222222222222}");
  entries = ListTrackRecovery();
  entry = std::ranges::find_if(
      entries, [&](auto const& candidate) { return fs::path(candidate.original) == offline; });
  Check(entry != entries.end(), "offline recovery record persists");
  auto const offlineId = entry->id;
  fs::rename(folder, hidden);
  Check(!RestoreDeletedTrack(offlineId).ok && fs::exists(entry->backup),
        "unavailable destination preserves recovery copy");
  fs::rename(hidden, folder);
  Check(RestoreDeletedTrack(offlineId).ok && fs::exists(offline),
        "restore can be retried after reconnecting");
  Check(IsNetworkTrack(L"\\\\server\\music\\track.mp3"), "UNC tracks select network recovery");
  Check(!IsNetworkTrack(path.wstring()), "local fixture retains ordinary recycle flow");
}

void PopupDismissalAndFxStates() {
  Session session;
  int backdropReleases = 0;
  struct Backdrop : Widget {
    int* releases;
    explicit Backdrop(int& count) : releases(&count) {}
    bool pointer(const PointerEvent& event) override {
      if (event.type == PointerEvent::Up) ++*releases;
      return true;
    }
  };
  auto backdrop = std::make_shared<Backdrop>(backdropReleases);
  session.window.setRoot(backdrop);
  backdrop->arrange({.w = 1000, .h = 800});
  Track track;
  Check(ReadTrackInfo(WriteWave("popup-dismiss.wav"), track), "popup fixture reads");
  ShowTrackDetails(track);
  auto* info = session.window.uiaPopups().back();
  Check(info->dismissOnBackdrop && !info->suspendWhenCovered,
        "information dismisses on backdrop and remains visible beneath child editors");
  Named(*info, L"Edit Track")->invoke();
  auto* editor = session.window.uiaPopups().back();
  Check(!editor->dismissOnBackdrop, "editor does not dismiss on backdrop");
  Check(editor->bounds().w >= info->bounds().w && editor->bounds().h >= info->bounds().h,
        "child editor fully covers the retained information card");
  SendMessageW(session.window.hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 1));
  Check(session.window.uiaPopups().size() == 2, "outside click cannot dismiss editor");
  session.window.closePopupsAfter(info);
  SendMessageW(session.window.hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 1));
  Check(session.window.uiaPopups().empty(), "outside click dismisses information");
  SendMessageW(session.window.hwnd(), WM_LBUTTONUP, 0, MAKELPARAM(1, 1));
  Check(backdropReleases == 0, "dismissal release cannot activate the underlying player");
  PlaybackFxButton fx([] {});
  fx.arrange({.w = 44, .h = 44});
  Animator::I().setFrameTime(NowMs() + 1000);
  auto const resting = Render(session, fx, 44, 44);
  Animator::I().setFrameTime(NowMs() + 2000);
  Check(resting == Render(session, fx, 44, 44), "paused FX icon has no decorative motion");
  ConfirmDeleteTrack(track);
  auto* confirmation = session.window.uiaPopups().back();
  auto const measured = confirmation->desired({.w = 1600, .h = 900});
  confirmation->arrange({.w = measured.w, .h = measured.h});
  auto const buttons = confirmation->children().back()->bounds();
  Check(buttons.y + buttons.h <= measured.h - 19.9f,
        "wrapped deletion dialog retains bottom button padding");
  Check(Named(*confirmation, L"Move to Recycle Bin") && Named(*confirmation, L"Cancel"),
        "deletion requires explicit confirmation");
  Check(session.window.focus() == Named(*confirmation, L"Cancel"),
        "destructive dialog initially focuses Cancel");
  Named(*confirmation, L"Cancel")->invoke();
  Check(std::filesystem::exists(PathFromUtf8(track.path)), "cancel keeps the audio file");
  track.path = "\\\\server\\music\\generated-confirmation.wav";
  ConfirmDeleteTrack(track);
  confirmation = session.window.uiaPopups().back();
  Check(confirmation->a11y.name == L"Permanently delete track?", "network title states permanence");
  Check(
      Named(*confirmation, L"Delete Permanently") && !Named(*confirmation, L"Move to Recycle Bin"),
      "network deletion requires explicitly permanent action");
  Check(Named(*confirmation,
              L"This file will not go to the Recycle Bin. It cannot be restored through Vaporwave "
              L"or the Windows Recycle Bin."),
        "network confirmation explains irreversibility");
  Check(session.window.focus() == Named(*confirmation, L"Cancel"), "network dialog focuses Cancel");
  Named(*confirmation, L"Cancel")->invoke();
  ShowTrackRecovery();
  Check(Named(*session.window.uiaPopups().back(),
              L"Restore recovery copies saved by earlier versions to their original location. New "
              L"network deletions are permanent. Existing files are never overwritten."),
        "existing recovery screen remains available with legacy wording");
}

void NumericAndDateInput() {
  Session session;
  auto field = std::make_shared<TextInput>();
  field->inputKind = TextInput::InputKind::Number;
  session.window.setRoot(field);
  field->arrange({.w = 400, .h = 40});
  HWND edit = nullptr;
  EnumChildWindows(
      session.window.hwnd(),
      [](HWND child, LPARAM context) -> BOOL {
        wchar_t name[32]{};
        GetClassNameW(child, name, 32);
        if (std::wstring_view(name) == L"Edit") *reinterpret_cast<HWND*>(context) = child;
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&edit));
  Check(edit != nullptr, "native numeric input exists");
  SendMessageW(edit, WM_CHAR, 'A', 0);
  Check(field->text().empty(), "number field rejects letters before mutation");
  SendMessageW(edit, WM_CHAR, '2', 0);
  Check(field->text() == L"2", "number field accepts digits");
  SendMessageW(edit, EM_SETSEL, 0, -1);
  SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"A1"));
  Check(field->text() == L"2", "invalid replacement preserves existing text and selection");
  SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"12"));
  Check(field->text() == L"12", "valid selected replacement works");
  SendMessageW(edit, WM_UNDO, 0, 0);
  Check(field->text() == L"2", "filtered replacement retains native undo");
  field->inputKind = TextInput::InputKind::Date;
  field->setText(L"");
  for (wchar_t c : std::wstring(L"20261217"))
    SendMessageW(edit, WM_CHAR, c, 0);
  Check(field->text() == L"2026-12-17", "date typing inserts separators");
  SendMessageW(edit, WM_CHAR, 'X', 0);
  Check(field->text() == L"2026-12-17", "date rejects letters without modifying value");
  SendMessageW(edit, EM_SETSEL, 0, -1);
  SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"2026-12"));
  Check(field->text() == L"2026-12", "partial month precision is supported");
}
void PointerLyricsRetainScroll() {
  Session session;
  std::wstring text;
  for (int i = 0; i < 100; ++i)
    text += L"A long embedded lyric line\n";
  auto lyric = std::make_shared<SelectableText>(text);
  auto scroll = std::make_shared<ScrollView>();
  scroll->setContent(lyric);
  session.window.setRoot(scroll);
  scroll->arrange({.w = 350, .h = 220});
  scroll->scrollTo(300, false);
  lyric->pointer({.type = PointerEvent::Down, .pos = {.x = 50, .y = 320}, .button = 1});
  Near(scroll->offset(), 300, 0.01);
  lyric->pointer({.type = PointerEvent::Up, .pos = {.x = 50, .y = 340}, .button = 1});
  Near(scroll->offset(), 300, 0.01);
}
void ExactExtensionSearch() {
  Session session;
  std::vector<Track> tracks;
  for (auto const* ext : {"flac", "MP3", "aiff", "m4a", "opus", "wav", "ape", "oddformat"}) {
    Track track;
    track.title = "FLAC title";
    track.path = std::string("C:\\Synthetic\\song.") + ext;
    FinalizeTrack(track);
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
  auto page = MakeSearchPage();
  session.window.setRoot(page);
  auto* list = dynamic_cast<TrackList*>(Named(*page, L"Search results"));
  Check(list != nullptr, "search list exists");
  for (auto const* query :
       {L".FLAC", L".mp3", L".aiff", L".m4a", L".opus", L".wav", L".ape", L".oddformat"}) {
    page->setFilter(query);
    Check(list->indices().size() == 1, "leading dot matches exactly one actual extension");
  }
  page->setFilter(L".fla");
  Check(list->indices().empty(), "extensions require an exact match");
  page->setFilter(L"FLAC");
  Check(list->indices().size() == 8, "ordinary text search still matches metadata");
}
void QueueHeaderMeasurements() {
  Session session;
  PanelDestination destination([] {});
  float const smallWidth = destination.measure({.w = 500, .h = 34}).w;
  destination.setBack(true);
  Animator::I().setFrameTime(NowMs() + 100);
  float const between = destination.measure({.w = 500, .h = 34}).w;
  Animator::I().setFrameTime(NowMs() + 400);
  float const largeWidth = destination.measure({.w = 500, .h = 34}).w;
  Check(smallWidth < between && between < largeWidth, "lyrics destination width grows smoothly");
  TextStyle style;
  now_playing_detail::QueueCountLabel count(style);
  count.setCount(1, false);
  Check(count.text() == L"1 song", "queue singular is correct");
  count.setCount(0, false);
  Check(count.text() == L"0 songs", "queue empty plural is correct");
}
void QueueHeaderReversesWithoutJump() {
  Session session;
  session.controller.lyrics.has = true;
  auto view = std::make_shared<NowPlayingView>();
  session.window.setRoot(view);
  view->openPanel(0);
  view->arrange({.w = 1500, .h = 850});
  Animator::I().setFrameTime(NowMs() + 1000);
  Render(session, *view, 1500, 850);
  auto findDestination = [&](auto&& self, Widget& root) -> PanelDestination* {
    if (auto* pill = dynamic_cast<PanelDestination*>(&root)) return pill;
    for (auto const& child : root.children())
      if (auto* pill = self(self, *child)) return pill;
    return nullptr;
  };
  auto* destination = findDestination(findDestination, *view);
  auto* clear = Named(*view, L"Clear Upcoming");
  Check(destination && clear, "queue header actions exist");
  auto* count = Named(*view, L"0 songs");
  Check(count != nullptr, "queue count exists");
  Near(count->bounds().y + count->bounds().h / 2,
       destination->bounds().y + destination->bounds().h / 2, 0.01);
  float const startX = destination->bounds().x;
  Animator::I().setFrameTime(NowMs());
  destination->invoke();
  Render(session, *view, 1500, 850);
  Near(destination->bounds().x, startX, 0.1);
  Check(clear->visible && !clear->a11y.enabled, "trash exits visually while disabled for lyrics");
  Sleep(110);
  Animator::I().setFrameTime(NowMs());
  Render(session, *view, 1500, 850);
  float const middleX = destination->bounds().x;
  Check(middleX > 16 && middleX < startX, "destination moves left through intermediate positions");
  destination->invoke();
  Render(session, *view, 1500, 850);
  Near(destination->bounds().x, middleX, 0.1);
  Check(clear->visible && clear->a11y.enabled,
        "rapid reversal restores trash without snapping visibility");
  Animator::I().setFrameTime(NowMs() + 1000);
  Render(session, *view, 1500, 850);
  Near(destination->bounds().x, startX, 0.1);
  auto* lyricsToggle = Named(*view, L"Lyrics");
  // The lower icon remains the same toggle even when the header destination is Back to Queue.
  view->openPanel(1);
  Animator::I().setFrameTime(NowMs() + 1000);
  Render(session, *view, 1500, 850);
  Check(!clear->visible, "trash finishes leaving in lyrics");
  Check(Named(*view, L"Back to Queue") != nullptr && lyricsToggle != nullptr,
        "lyrics retains a clear return action");
}
void TrackEditorDraftAndSave() {
  Session session;
  session.window.setRoot(std::make_shared<Widget>());
  auto path = WriteWave("ui-editor.wav");
  Track track;
  Check(ReadTrackInfo(path, track), "editor UI fixture reads");
  auto const original = ReadText(path);
  auto input = [](auto&& self, Widget& root, std::wstring_view name) -> TextInput* {
    if (auto* field = dynamic_cast<TextInput*>(&root); field && field->a11y.name == name)
      return field;
    for (auto const& child : root.children())
      if (auto* field = self(self, *child, name)) return field;
    return nullptr;
  };
  ShowTrackDetails(track);
  auto open = [&] {
    auto popups = session.window.uiaPopups();
    Check(popups.size() == 1, "one details popup");
    auto* pencil = Named(*popups.front(), L"Edit Track");
    Check(pencil && pencil->a11y.enabled, "track details has an edit pencil");
    pencil->invoke();
  };
  auto wait = [&](auto condition) {
    double const until = NowMs() + 5000;
    while (!condition() && NowMs() < until) {
      auto popups = session.window.uiaPopups();
      if (!popups.empty()) Render(session, *popups.back(), 800, 750);
      MSG message{};
      while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
      }
      Sleep(10);
    }
    Check(condition(), "asynchronous editor operation completes");
  };
  open();
  Check(session.window.uiaPopups().size() == 2, "information remains beneath editor");
  Check(!session.window.focusVisible(), "mouse-opened editor has no keyboard focus ring");
  auto* editor = session.window.uiaPopups().back();
  auto* title = input(input, *editor, L"Title");
  Check(title != nullptr, "editor contains title input");
  wait([&] { return title->a11y.enabled; });
  Check(title->text().empty(), "editor shows absent tags without the filename fallback");
  auto* save = Named(*editor, L"Save Track");
  Check(save && !save->a11y.enabled, "unchanged draft cannot save");
  title->setText(L"UI edited title");
  title->onChange(title->text());
  Check(save->a11y.enabled, "changed valid draft can save");
  auto* date = input(input, *editor, L"Recording Date");
  date->setText(L"2026-02-30");
  date->onChange(date->text());
  Check(!save->a11y.enabled, "invalid date disables Save");
  date->setText(L"");
  date->onChange(date->text());
  Named(*editor, L"Close track editor")->invoke();
  Check(session.window.uiaPopups().size() == 3, "dirty cancel asks before discarding");
  Check(session.window.uiaPopups().back()->captureKey(KeyEvent{.vk = VK_ESCAPE}),
        "Escape is handled by discard prompt");
  Check(session.window.uiaPopups().size() == 2 && title->text() == L"UI edited title",
        "Escape keeps draft open and intact");
  Named(*editor, L"Close track editor")->invoke();
  Named(*session.window.uiaPopups().back(), L"Discard")->invoke();
  Check(ReadText(path) == original, "discard leaves the original byte-identical");
  open();
  editor = session.window.uiaPopups().back();
  title = input(input, *editor, L"Title");
  wait([&] { return title->a11y.enabled; });
  title->setText(L"UI edited title");
  title->onChange(title->text());
  Named(*editor, L"Save Track")->invoke();
  wait([&] { return session.window.uiaPopups().size() == 1; });
  Track updated;
  Check(ReadTrackInfo(path, updated) && updated.title == "UI edited title",
        "editor Save writes tags and returns to refreshed details");
  Check(session.window.uiaPopups().front()->a11y.name == L"UI edited title",
        "details title refreshed");
}
}  // namespace

std::span<const Case> FieldCases() {
  static const Case cases[] = {
      {.name = "recycle-generated-fixture", .run = RecycleGeneratedFixture},
      {.name = "legacy-network-recovery", .run = LegacyNetworkRecovery},
      {.name = "popup-dismissal-fx-states", .run = PopupDismissalAndFxStates},
      {.name = "artwork-rotation-pixels", .run = ArtworkRotationMatchesPixels},
      {.name = "numeric-date-entry", .run = NumericAndDateInput},
      {.name = "embedded-lyrics-pointer-scroll", .run = PointerLyricsRetainScroll},
      {.name = "queue-header-measurements", .run = QueueHeaderMeasurements},
      {.name = "queue-header-reversal", .run = QueueHeaderReversesWithoutJump},
      {.name = "exact-extension-search", .run = ExactExtensionSearch},
      {.name = "track-editor-draft-and-save", .run = TrackEditorDraftAndSave},
      {.name = "pasted-colour-and-slider-defaults", .run = PastedColourAndSliderDefaults},
      {.name = "text-scrolls-with-field", .run = TextScrollsWithField},
      {.name = "search-focus-outline", .run = SearchOutlineFollowsFocus},
      {.name = "deck-follows-theme", .run = DeckFollowsTheme},
      {.name = "stable-text-glyphs", .run = TextGlyphsStayStable},
      {.name = "ctrl-backspace-word-deletion", .run = ControlBackspaceDeletesWord},
      {.name = "search-glyph-entry-and-removal", .run = SearchGlyphEntryAndRemoval},
      {.name = "fractional-text-motion", .run = FractionalTextMotion},
      {.name = "search-filter-identity-and-empty-motion", .run = SearchFilteringTracksIdentity},
      {.name = "search-sort-scroll", .run = SearchSortScrollsSmoothly}};
  return cases;
}
}  // namespace vw::tests
