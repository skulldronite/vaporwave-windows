#include "TestSupport.h"
#include "MediaFixtures.h"
#include "core/App.h"
#include "ui/AccentRoles.h"
#include "ui/CardShuffle.h"
#include "ui/SettingsInternal.h"
#include "ui/RowCache.h"
#include "ui/TextInput.h"
#include "ui/EmptyState.h"
#include "ui/TrackList.h"
#include "ui/Window.h"
#include "ui/TrackDetails.h"
#include "library/TagReader.h"
#include "util/Apartment.h"

#include <algorithm>
#include <array>
#include <cmath>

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
    pixels.insert(pixels.end(), map.bits + y * map.pitch, map.bits + y * map.pitch + size.width * 4);
  Check(SUCCEEDED(read->Unmap()), "unmap rendered pixels");
  return pixels;
}

std::vector<unsigned char> Render(Session& session, Widget& button, UINT width = 400, UINT height = 80) {
  auto* dc = session.window.gfx().dc();
  ComPtr<ID2D1Bitmap1> target;
  auto const props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0, props, &target)), "icon target");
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
    for (auto const& child : widget.children()) self(self, *child);
  };
  find(find, *page);
  Check(picker != nullptr, "existing hue slider remains available");
  picker->arrange(Rect{.w = 300, .h = 30});
  picker->pointer(PointerEvent{.type = PointerEvent::Down, .pos = {100, 15}, .button = 1});
  picker->pointer(PointerEvent{.type = PointerEvent::Up, .pos = {100, 15}, .button = 1});
  float hue = 0, saturation = 0, brightness = 0;
  ToHsv(Color{settings.customRgb[1][0], settings.customRgb[1][1], settings.customRgb[1][2]},
        hue, saturation, brightness);
  Near(saturation, ColorPicker::kSat, 1e-5);
  Near(brightness, ColorPicker::kVal, 1e-5);
  Check(hex->text().starts_with(L"#") && hex->text().size() == 7,
        "touching hue slider replaces pasted text with its generated hex");
  for (bool dark : {false, true})
    for (uint32_t rgb : {0x000000u, 0xFFFFFFu, 0x808080u, 0xFFFF00u, 0x001122u, 0xEEE0D0u}) {
      Palette const palette = BuildPalette(dark, dark, ColorKind::Custom, Rgb(rgb));
      Check(ContrastRatio(palette.primary, palette.highest) >= 2.99f,
            "extreme pasted colours produce visible accents");
      Check(ContrastRatio(palette.primary, palette.onPrimary) >= 4.49f,
            "button foreground remains readable");
      Check(palette.onPrimary.r == 1 && palette.onPrimary.g == 1 && palette.onPrimary.b == 1,
            "every custom hue consistently uses white controls");
    }
  for (auto kind : {ColorKind::Default, ColorKind::NeonPink, ColorKind::Custom})
    for (bool dark : {false, true}) {
      Palette const palette = BuildPalette(dark, false, kind, Rgb(0xD94C4C));
      Check(ContrastRatio(palette.primary, palette.onPrimary) >= 4.5f,
            "all theme choices keep white controls readable");
      Check(palette.onPrimary.r == 1 && palette.onPrimary.g == 1 && palette.onPrimary.b == 1,
            "all theme choices use white controls");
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
  SetPalette(BuildPalette(true, true, ColorKind::Custom, Rgb(0xD94C4C)));
  auto const red = Render(session, deck, 80, 80);
  SetPalette(BuildPalette(true, true, ColorKind::Custom, Rgb(0x4C7DD9)));
  auto const blue = Render(session, deck, 80, 80);
  Check(red == blue, "light card decoration is independent of the accent");
  size_t whiteFaces = 0;
  for (size_t i = 0; i < red.size(); i += 4)
    if (red[i] > 210 && red[i + 1] > 210 && red[i + 2] > 210 &&
        blue[i] > 210 && blue[i + 1] > 210 && blue[i + 2] > 210)
      ++whiteFaces;
  Check(whiteFaces > 100, "the card faces stay white across themes");
  session.controller.user.settings.darkShuffleCards = true;
  auto const dark = Render(session, deck, 80, 80);
  SetPalette(BuildPalette(true, true, ColorKind::Custom, Rgb(0xD94C4C)));
  Check(Render(session, deck, 80, 80) == dark, "dark card decoration is independent of the accent");
  SetPalette(BuildPalette(true, true, ColorKind::Custom, Rgb(0x4C7DD9)));
  size_t darkWhiteFaces = 0;
  for (size_t i = 0; i < dark.size(); i += 4)
    if (dark[i] > 210 && dark[i + 1] > 210 && dark[i + 2] > 210) ++darkWhiteFaces;
  Check(dark != blue && darkWhiteFaces < whiteFaces / 2,
        "dark card preference changes surfaces without replacing the deal design");
  session.controller.user.settings.darkShuffleCards = false;
  Check(Render(session, deck, 80, 80) == blue, "white card preference restores exact original surfaces");
  deck.progress = 0.55f;
  auto const mid = Render(session, deck, 80, 80);
  Check(mid != blue, "approved deal animation remains");
  SetPalette(BuildPalette(true, true, ColorKind::Custom, Rgb(0x208060)));
  Check(mid == Render(session, deck, 80, 80), "moving deck also keeps its neutral decoration");
}

void TextGlyphsStayStable() {
  Session session;
  // Exercise a real edit session: initialize EDIT with a visible, non-activated owner.
  ShowWindow(session.window.hwnd(), SW_SHOWNOACTIVATE);
  Palette palette = BuildPalette(true, true, ColorKind::Default, {});
  palette.highest = palette.high;
  SetPalette(palette);
  auto input = std::make_shared<TextInput>();
  input->searchIcon = false;
  input->setText(L"22 #7B9C8A stable glyphs");
  session.window.setRoot(input);
  input->arrange({.w = 240, .h = 40});
  bool topLevelEditor = false;
  EnumThreadWindows(GetCurrentThreadId(), [](HWND native, LPARAM context) -> BOOL {
    wchar_t name[64]{};
    GetClassNameW(native, name, 64);
    if (std::wstring_view(name) == L"VaporwaveEditHost")
      *reinterpret_cast<bool*>(context) = true;
    return TRUE;
  }, reinterpret_cast<LPARAM>(&topLevelEditor));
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
  EnumChildWindows(session.window.hwnd(), [](HWND child, LPARAM context) -> BOOL {
    wchar_t name[32]{};
    GetClassNameW(child, name, 32);
    if (std::wstring_view(name) == L"Edit")
      *reinterpret_cast<HWND*>(context) = child;
    return TRUE;
  }, reinterpret_cast<LPARAM>(&edit));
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
  EnumChildWindows(session.window.hwnd(), [](HWND child, LPARAM context) -> BOOL {
    wchar_t name[32]{};
    GetClassNameW(child, name, 32);
    if (std::wstring_view(name) == L"Edit") *reinterpret_cast<HWND*>(context) = child;
    return TRUE;
  }, reinterpret_cast<LPARAM>(&edit));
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
      if (cached) cache.paint(painter, {.w = 240, .h = 50}, true, draw);
      else draw(painter);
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
            std::string(cached ? "cached" : "live") + " fractional text step: " +
                std::to_string(next - previous));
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
  Check(items->realized(0) == retained, "rapid reversal revives the departing track without duplicates");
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
  Check(returning != Render(session, *page, 1100, 500), "returning matches and empty-state exit animate");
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
void TrackEditorDraftAndSave() {
  Session session;
  session.window.setRoot(std::make_shared<Widget>());
  auto path = WriteWave("ui-editor.wav");
  Track track;
  Check(ReadTrackInfo(path, track), "editor UI fixture reads");
  auto const original = ReadText(path);
  auto input = [](auto&& self, Widget& root, std::wstring_view name) -> TextInput* {
    if (auto* field = dynamic_cast<TextInput*>(&root); field && field->a11y.name == name) return field;
    for (auto const& child : root.children()) if (auto* field = self(self, *child, name)) return field;
    return nullptr;
  };
  ShowTrackDetails(track);
  auto open = [&] {
    auto popups = session.window.uiaPopups();
    Check(popups.size() == 1, "one details popup");
    auto* pencil = Named(*popups.front(), L"Edit track");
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
        TranslateMessage(&message); DispatchMessageW(&message);
      }
      Sleep(10);
    }
    Check(condition(), "asynchronous editor operation completes");
  };
  open();
  auto* editor = session.window.uiaPopups().front();
  auto* title = input(input, *editor, L"Title");
  Check(title != nullptr, "editor contains title input");
  wait([&] { return title->a11y.enabled; });
  Check(title->text().empty(), "editor shows absent tags without the filename fallback");
  auto* save = Named(*editor, L"Save");
  Check(save && !save->a11y.enabled, "unchanged draft cannot save");
  title->setText(L"UI edited title"); title->onChange(title->text());
  Check(save->a11y.enabled, "changed valid draft can save");
  auto* date = input(input, *editor, L"Recording Date");
  date->setText(L"2026-02-30"); date->onChange(date->text());
  Check(!save->a11y.enabled, "invalid date disables Save");
  date->setText(L""); date->onChange(date->text());
  Named(*editor, L"Cancel")->invoke();
  Check(session.window.uiaPopups().size() == 2, "dirty cancel asks before discarding");
  Check(session.window.uiaPopups().back()->captureKey(KeyEvent{.vk = VK_ESCAPE}), "Escape is handled by discard prompt");
  Check(session.window.uiaPopups().size() == 1 && title->text() == L"UI edited title", "Escape keeps draft open and intact");
  Named(*editor, L"Cancel")->invoke();
  Named(*session.window.uiaPopups().back(), L"Discard")->invoke();
  Check(ReadText(path) == original, "discard leaves the original byte-identical");
  open();
  editor = session.window.uiaPopups().front();
  title = input(input, *editor, L"Title");
  wait([&] { return title->a11y.enabled; });
  title->setText(L"UI edited title"); title->onChange(title->text());
  Named(*editor, L"Save")->invoke();
  wait([&] { return session.window.uiaPopups().front()->a11y.name != L"Track Editor"; });
  Track updated;
  Check(ReadTrackInfo(path, updated) && updated.title == "UI edited title", "editor Save writes tags and returns to refreshed details");
  Check(session.window.uiaPopups().front()->a11y.name == L"UI edited title", "details title refreshed");
}
}  // namespace

std::span<const Case> FieldCases() {
  static const Case cases[] = {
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

