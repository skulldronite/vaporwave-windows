// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "FieldTestSupport.h"
#include "MediaFixtures.h"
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

namespace vw::tests::field {
using namespace cr;
using Session = UiSession;

void PastedColourAndSliderDefaults() {
  Session session;
  session.controller.user.settings.appearance = 2;
  session.window.applyTheme();
  auto const page = std::make_shared<settings_detail::SettingsPage>();
  session.window.setRoot(page);
  auto* hex = dynamic_cast<TextInput*>(Named(*page, L"Colour as hex"));
  Check(hex != nullptr, "hex field exists");
  hex->setText(L"  #7b9C8a\r\n");
  hex->onChange(hex->text());
  auto const& settings = session.controller.user.settings;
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
  auto const find = [&](auto&& self, Widget& widget) -> void {
    if (auto* candidate = dynamic_cast<ColorPicker*>(&widget); candidate && !picker)
      picker = candidate;
    for (auto const& child : widget.children())
      self(self, *child);
  };
  find(find, *page);
  Check(picker != nullptr, "existing hue slider remains available");
  picker->arrange(Rect{.w = 300, .h = 30});
  picker->pointer(
      PointerEvent{.type = PointerEvent::Down, .pos = {.x = 100, .y = 15}, .button = 1});
  picker->pointer(PointerEvent{.type = PointerEvent::Up, .pos = {.x = 100, .y = 15}, .button = 1});
  float hue = 0, saturation = 0, brightness = 0;
  ToHsv(Color{.r = settings.customRgb[1][0],
              .g = settings.customRgb[1][1],
              .b = settings.customRgb[1][2]},
        hue, saturation, brightness);
  Near(saturation, ColorPicker::kSat, 1e-5);
  Near(brightness, ColorPicker::kVal, 1e-5);
  Check(hex->text().starts_with(L'#') && hex->text().size() == 7,
        "touching hue slider replaces pasted text with its generated hex");
  const Slider* saturationControl = nullptr;
  const Slider* brightnessControl = nullptr;
  auto const findCalibration = [&](auto&& self, Widget& widget) -> void {
    if (auto const* slider = dynamic_cast<Slider*>(&widget)) {
      if (slider->a11y.name == L"Saturation") saturationControl = slider;
      if (slider->a11y.name == L"Brightness") brightnessControl = slider;
    }
    for (auto const& child : widget.children())
      self(self, *child);
  };
  findCalibration(findCalibration, *page);
  Check((saturationControl == nullptr) && (brightnessControl == nullptr),
        "temporary calibration controls are removed");
  Near(ColorPicker::kSat, 0.80, 1e-6);
  for (auto const [x, expected] : {std::pair{13.0f, 0.0f}, std::pair{287.0f, 330.0f}}) {
    picker->pointer({.type = PointerEvent::Down, .pos = {.x = x, .y = 15}, .button = 1});
    picker->pointer({.type = PointerEvent::Up, .pos = {.x = x, .y = 15}, .button = 1});
    ToHsv(Color{.r = settings.customRgb[1][0],
                .g = settings.customRgb[1][1],
                .b = settings.customRgb[1][2]},
          hue, saturation, brightness);
    Near(hue, expected, 0.001);
    Near(saturation, 0.80, 1e-5);
    Near(brightness, 0.85, 1e-5);
  }
  for (bool const dark : {false, true})
    for (uint32_t const rgb : {0x000000u, 0xFFFFFFu, 0x808080u, 0xFFFF00u, 0x001122u, 0xEEE0D0u}) {
      Palette const palette = BuildPalette(dark, ColorKind::Custom, Rgb(rgb));
      Check(ContrastRatio(palette.primary, palette.highest) >= 2.99f,
            "extreme pasted colours produce visible accents");
      Check(ContrastRatio(palette.primary, palette.onPrimary) >= 4.49f,
            "button foreground remains readable");
      Check(palette.onPrimary.r == 1 && palette.onPrimary.g == 1 && palette.onPrimary.b == 1,
            "every custom hue consistently uses white controls");
    }
  for (auto const kind : {ColorKind::Default, ColorKind::NeonPink, ColorKind::Custom})
    for (bool const dark : {false, true}) {
      Palette const palette = BuildPalette(dark, kind, Rgb(0xD94C4C));
      Check(ContrastRatio(palette.primary, palette.onPrimary) >= 4.5f,
            "all theme choices keep white controls readable");
      Check(palette.onPrimary.r == 1 && palette.onPrimary.g == 1 && palette.onPrimary.b == 1,
            "all theme choices use white controls");
    }
  for (bool const dark : {false, true}) {
    auto const reference = BuildPalette(dark, ColorKind::Default, Rgb(0));
    for (auto const kind : {ColorKind::Default, ColorKind::NeonPink, ColorKind::Custom}) {
      auto const palette = BuildPalette(dark, kind, Rgb(0xD94C4C));
      for (Color const surface :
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
        for (Color const fill : {palette.primary, palette.secondary, palette.tertiary})
          Check(ContrastRatio(fill, palette.onPrimary) >= 4.5f,
                "curated fills retain readable white controls");
      }
    }
  }
}

void TextScrollsWithField() {
  Session session;
  auto const scroll = std::make_shared<ScrollView>();
  auto const column = std::make_shared<Stack>(true);
  auto const input = std::make_shared<TextInput>();
  input->searchIcon = false;
  input->setText(L"#7B9C8A");
  auto const space = std::make_shared<Widget>();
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
  auto const input = std::make_shared<TextInput>(L"Search songs, artists or albums");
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

namespace {
class Deck : public Widget {
 public:
  void paint(Painter& p) override {
    DrawCardShuffle(p, Point{.x = 40, .y = 40}, 32, progress, CardSuit::Heart, CardSuit::Club);
  }
  float progress = 1;
};
}  // namespace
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
  auto const input = std::make_shared<TextInput>();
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
  auto const input = std::make_shared<TextInput>();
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
    KeyboardRestore(const KeyboardRestore&) = delete;
    KeyboardRestore& operator=(const KeyboardRestore&) = delete;
    KeyboardRestore(KeyboardRestore&&) = delete;
    KeyboardRestore& operator=(KeyboardRestore&&) = delete;
    BYTE original[256]{};
    KeyboardRestore() { GetKeyboardState(original); }
    ~KeyboardRestore() { SetKeyboardState(original); }
  } const restore{};
  BYTE keys[256]{};
  keys[VK_CONTROL] = keys[VK_LCONTROL] = 0x80;
  Check(SetKeyboardState(keys) != FALSE, "set thread-local Ctrl state");
  auto const removeWord = [&] {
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
  auto const input = std::make_shared<TextInput>();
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
  for (WPARAM const character : {WPARAM{L's'}, WPARAM{VK_BACK}}) {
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

}  // namespace vw::tests::field

namespace vw::tests {

std::span<const Case> FieldCases() {
  static const Case cases[] = {
      {.name = "recycle-generated-fixture", .run = field::RecycleGeneratedFixture},
      {.name = "legacy-network-recovery", .run = field::LegacyNetworkRecovery},
      {.name = "popup-dismissal-fx-states", .run = field::PopupDismissalAndFxStates},
      {.name = "artwork-rotation-pixels", .run = field::ArtworkRotationMatchesPixels},
      {.name = "numeric-date-entry", .run = field::NumericAndDateInput},
      {.name = "embedded-lyrics-pointer-scroll", .run = field::PointerLyricsRetainScroll},
      {.name = "queue-header-measurements", .run = field::QueueHeaderMeasurements},
      {.name = "queue-header-reversal", .run = field::QueueHeaderReversesWithoutJump},
      {.name = "exact-extension-search", .run = field::ExactExtensionSearch},
      {.name = "track-editor-draft-and-save", .run = field::TrackEditorDraftAndSave},
      {.name = "pasted-colour-and-slider-defaults", .run = field::PastedColourAndSliderDefaults},
      {.name = "text-scrolls-with-field", .run = field::TextScrollsWithField},
      {.name = "search-focus-outline", .run = field::SearchOutlineFollowsFocus},
      {.name = "deck-follows-theme", .run = field::DeckFollowsTheme},
      {.name = "stable-text-glyphs", .run = field::TextGlyphsStayStable},
      {.name = "ctrl-backspace-word-deletion", .run = field::ControlBackspaceDeletesWord},
      {.name = "search-glyph-entry-and-removal", .run = field::SearchGlyphEntryAndRemoval},
      {.name = "fractional-text-motion", .run = field::FractionalTextMotion},
      {.name = "search-filter-identity-and-empty-motion",
       .run = field::SearchFilteringTracksIdentity},
      {.name = "search-sort-scroll", .run = field::SearchSortScrollsSmoothly}};
  return cases;
}

}  // namespace vw::tests
