// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Switching the language while the app runs, and whether every language's texts fit the interface.
#include "TestSupport.h"
#include "core/App.h"
#include "core/Language.h"
#include "ui/Shell.h"
#include "ui/Window.h"
#include "util/Apartment.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <iostream>
#include <iterator>
#include <memory>
#include <ranges>
#include <set>
#include <string>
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
    Check(apartment.ok(), "language ui apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "isolated language window");
  }
  ~Session() {
    SetInterfaceRebuilder({});
    SetLanguage("en");
    Animator::I().setFrameTime(frameTime);
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  double frameTime = FrameTimeMs();
  ComApartment apartment;
  Controller controller;
  Window window;
};

void Layout(Widget& root, float width, float height) {
  root.measure(Size{.w = width, .h = height});
  root.arrange(Rect{.w = width, .h = height});
}

bool HasLabel(Widget& root, const std::wstring& text) {
  if (auto const* label = dynamic_cast<Label*>(&root); label != nullptr && label->text() == text)
    return true;
  return std::ranges::any_of(root.children(),
                             [&](const auto& child) { return HasLabel(*child, text); });
}

std::atomic<int>& Notified() {
  static std::atomic<int> value = 0;
  return value;
}

void LiveSwitch() {
  Session session;
  auto shell = std::make_unique<Shell>(session.window);
  session.window.setRoot(shell->root());
  shell->navigate(Dest::Settings);
  SetInterfaceRebuilder([&] {  // the same rebuild main() does
    auto fresh = std::make_unique<Shell>(session.window);
    session.window.setRoot(fresh->root());
    fresh->navigate(Dest::Settings);
    shell.swap(fresh);
  });
  OnLanguageChanged([] { ++Notified(); });
  Layout(*shell->root(), 1100, 700);
  Check(HasLabel(*shell->root(), L"Language"), "the settings page starts in English");
  int const before = Notified().load();

  ChangeLanguage("es");
  Layout(*shell->root(), 1100, 700);
  Check(session.controller.user.settings.language == "es", "the new language is saved");
  Check(std::string_view(vw::CurrentLanguage().code) == "es", "and in use");
  Check(HasLabel(*shell->root(), L"Idioma"), "the interface was built again in Spanish");
  Check(!HasLabel(*shell->root(), L"Language"), "no English heading is left");
  Check(Notified().load() == before + 1, "listeners are told once");

  ChangeLanguage("es");
  Check(Notified().load() == before + 1, "choosing the same language does nothing");
  ChangeLanguage("xx");
  Check(session.controller.user.settings.language == "es", "an unknown language is ignored");

  ChangeLanguage("ja");
  Layout(*shell->root(), 1100, 700);
  Check(HasLabel(*shell->root(), Tr(L"Language")) && !HasLabel(*shell->root(), L"Idioma"),
        "switching again replaces the previous language");
  ChangeLanguage("en");
  Layout(*shell->root(), 1100, 700);
  Check(HasLabel(*shell->root(), L"Language"), "and English comes back");
  Check(session.controller.user.settings.language == "en", "saved as English");
}

// ---- text that does not fit ----
struct Finding {
  std::string where;  // page, width and the widget's place in the tree
  std::string text;
};

std::string Utf8(const std::wstring& text) {
  return Narrow(text);
}

// `trimmed`: inside the player bar, whose song texts are meant to end in "..." when they are long.
void Walk(Window& window, Widget& node, const std::string& where, int& index,
          std::vector<Finding>& out, bool trimmed = false) {
  ++index;
  if (!node.visible) return;
  auto const place = where + "#" + std::to_string(index);
  Rect const box = node.bounds();
  if (auto const* label = dynamic_cast<Label*>(&node); label != nullptr && box.w > 0) {
    auto const natural = window.text().measure(label->text(), label->style, 10000);
    // Only single-line text is cut by a narrow space; wrapping text grows taller instead.
    bool const tooWide =
        !trimmed && label->style.trim && natural.widthIncludingTrailingWhitespace > box.w + 1;
    auto const wrapped = window.text().measure(label->text(), label->style, box.w);
    bool const tooTall = wrapped.height > box.h + 1 && box.h > 0;
    if (tooWide || tooTall)
      out.push_back({.where = place,
                     .text = std::string(tooWide ? "[cut] " : "[tall] ") + Utf8(label->text())});
  } else if (auto const* button = dynamic_cast<Button*>(&node); button != nullptr && box.w > 0) {
    auto const natural = window.text().measure(button->label(), button->style);
    if (natural.widthIncludingTrailingWhitespace + 36 > box.w + 1)
      out.push_back({.where = place, .text = Utf8(button->label())});
  }
  trimmed = trimmed || dynamic_cast<PlayerBar*>(&node) != nullptr;
  for (auto const& child : node.children())
    Walk(window, *child, where, index, out, trimmed);
}

std::vector<Finding> Scan(Session& session) {
  std::vector<Finding> out;
  struct Screen {
    const char* name;
    std::shared_ptr<Widget> (*make)();
  };
  static const Screen screens[] = {
      {.name = "settings",
       .make = [] { return std::static_pointer_cast<Widget>(MakeSettingsPage()); }},
      {.name = "effects", .make = [] { return std::static_pointer_cast<Widget>(MakeFxPage()); }},
      {.name = "albums",
       .make = [] { return std::static_pointer_cast<Widget>(MakeGroupsPage(0)); }},
      {.name = "playlists",
       .make = [] { return std::static_pointer_cast<Widget>(MakeGroupsPage(3)); }},
      {.name = "tracks",
       .make = [] { return std::static_pointer_cast<Widget>(MakeTracksPage(false)); }},
      {.name = "favourites",
       .make = [] { return std::static_pointer_cast<Widget>(MakeTracksPage(true)); }}};
  for (float const width : {820.0f, 1100.0f, 1500.0f}) {
    Shell const shell(session.window);
    Layout(*shell.root(), width, 700);
    int index = 0;
    Walk(session.window, *shell.root(), "shell@" + std::to_string(static_cast<int>(width)), index,
         out);
    for (auto const& screen : screens) {
      auto const page = screen.make();
      Layout(*page, width - 100, 640);
      index = 0;
      Walk(session.window, *page,
           std::string(screen.name) + "@" + std::to_string(static_cast<int>(width)), index, out);
    }
  }
  return out;
}

void TextFits() {
  Session session;
  SetLanguage("en");
  std::set<std::string> english;
  std::ranges::transform(Scan(session), std::inserter(english, english.end()),
                         [](auto const& finding) { return finding.where; });
  int total = 0;
  for (const Language& language : Languages()) {
    if (std::string_view(language.code) == "en") continue;
    SetLanguage(language.code);
    std::vector<Finding> fresh;
    std::ranges::copy_if(Scan(session), std::back_inserter(fresh),
                         [&](auto const& finding) { return !english.contains(finding.where); });
    for (auto const& finding : fresh)
      std::cout << "OVERFLOW " << language.code << " " << finding.where << " " << finding.text
                << "\n";
    total += static_cast<int>(fresh.size());
  }
  Check(total == 0, "no translated text is cut off or runs outside its space");
}

// ---- right to left ----
std::vector<float> InkPerColumn(Session& session, Widget& widget, UINT width, UINT height,
                                bool mirror) {
  auto* dc = session.window.gfx().dc();
  ComPtr<ID2D1Bitmap1> target;
  auto const props = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_TARGET,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0, props, &target)),
        "rtl target");
  dc->SetTarget(target.Get());
  dc->SetDpi(96, 96);
  dc->SetTransform(D2D1::Matrix3x2F::Identity());
  dc->BeginDraw();
  dc->Clear(D2D1::ColorF(0, 0, 0, 0));
  {
    Painter painter(dc, &session.window.text());
    if (mirror) painter.mirrorAcross(static_cast<float>(width));
    widget.paint(painter);
  }
  Check(SUCCEEDED(dc->EndDraw()), "rtl widget renders");
  dc->SetTarget(nullptr);
  ComPtr<ID2D1Bitmap1> read;
  auto const readProps = D2D1::BitmapProperties1(
      D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  Check(SUCCEEDED(dc->CreateBitmap(D2D1::SizeU(width, height), nullptr, 0, readProps, &read)) &&
            SUCCEEDED(read->CopyFromBitmap(nullptr, target.Get(), nullptr)),
        "rtl readback");
  D2D1_MAPPED_RECT map{};
  Check(SUCCEEDED(read->Map(D2D1_MAP_OPTIONS_READ, &map)), "rtl map");
  std::vector<float> columns(width, 0.0f);
  for (UINT y = 0; y < height; ++y)
    for (UINT x = 0; x < width; ++x)
      columns[x] += static_cast<float>(map.bits[y * map.pitch + x * 4 + 3]);
  read->Unmap();
  return columns;
}

int InkStart(const std::vector<float>& columns) {
  int at = 0;
  while (std::cmp_less(at, columns.size()) && columns[static_cast<size_t>(at)] <= 0)
    ++at;
  return at;
}

int InkEnd(const std::vector<float>& columns) {  // one past the last column with ink
  int at = static_cast<int>(columns.size());
  while (at > 0 && columns[static_cast<size_t>(at - 1)] <= 0)
    --at;
  return at;
}

// The columns that hold ink, so that two drawings at different places can be compared.
std::vector<float> Segment(const std::vector<float>& columns) {
  return {columns.begin() + InkStart(columns), columns.begin() + InkEnd(columns)};
}

// The least difference over a shift of a few columns (a pixel of rounding is not a difference).
float Difference(const std::vector<float>& a, const std::vector<float>& b) {
  float best = 1e30f;
  for (int shift = -3; shift <= 3; ++shift) {
    float sum = 0;
    for (int i = 0; std::cmp_less(i, a.size()); ++i) {
      int const at = i + shift;
      float const other =
          at >= 0 && std::cmp_less(at, b.size()) ? b[static_cast<size_t>(at)] : 0.0f;
      sum += std::abs(a[static_cast<size_t>(i)] - other);
    }
    best = std::min(best, sum);
  }
  return best;
}

void RtlText() {
  Session session;
  auto& engine = session.window.text();
  TextStyle const style;
  SetLanguage("en");
  engine.layout(L"x", style, 300);  // the engine follows the language when it lays text out
  Check(!engine.rtl(), "English is left to right");
  SetLanguage("ar");
  engine.layout(L"x", style, 300);
  Check(engine.rtl(), "Arabic is right to left");
  auto const arabic = engine.layout(L"\u0645\u0631\u062d\u0628\u0627", style, 300);
  Check(arabic->GetReadingDirection() == DWRITE_READING_DIRECTION_RIGHT_TO_LEFT,
        "Arabic text reads from the right");
  Check(arabic->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_TRAILING,
        "a single line is laid out where a left to right line sits; the mirroring moves it");
  auto const latin = engine.layout(L"Label", style, 300);
  Check(latin->GetReadingDirection() == DWRITE_READING_DIRECTION_LEFT_TO_RIGHT,
        "an English song title stays left to right in an Arabic window");
  Check(latin->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_LEADING, "and sits at the left edge");
  TextStyle wrapping;
  wrapping.trim = false;
  std::wstring const long_text = L"A paragraph long enough to need several lines in a narrow box";
  auto const paragraph = engine.layout(long_text, wrapping, 80);
  Check(paragraph->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_TRAILING,
        "a paragraph is flush with the side its mirrored box starts from");
  auto const centred = [&] {
    TextStyle middle;
    middle.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    return engine.layout(L"Label", middle, 300);
  }();
  Check(centred->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_CENTER, "centred text stays centred");
}

void RtlMirrorRender() {
  Session session;
  Label label(L"Rkd Pqf Jb", TextStyle{});  // not the same read backwards
  label.measure(Size{.w = 300, .h = 40});
  label.arrange(Rect{.x = 0, .y = 0, .w = 300, .h = 40});
  SetLanguage("en");
  auto const plain = InkPerColumn(session, label, 300, 40, false);
  SetLanguage("ar");
  auto const mirrored = InkPerColumn(session, label, 300, 40, true);
  int const width = InkEnd(plain) - InkStart(plain);
  Check(InkStart(plain) <= 2, "left to right text starts at the left edge");
  Check(InkStart(mirrored) >= 300 - width - 4, "mirrored text ends at the right edge");
  auto const flat = Segment(plain), shown = Segment(mirrored);
  std::vector<float> const turned(flat.rbegin(), flat.rend());
  float const same = Difference(flat, shown), backwards = Difference(turned, shown);
  Check(same < 0.6f * backwards, "the letters are not drawn backwards");
}

// Draws whole frames through the window itself. The device context keeps its transform from one
// frame to the next, so a mirror that is stacked on it flips every other frame (flicker) and
// stays flipped when the language goes back to English.
void RtlFrames() {
  Session session;
  session.window.setRoot(std::make_shared<Label>(L"Lilly Tilt", TextStyle{}));
  auto const frame = [&](const char* language) {
    SetLanguage(language);
    SendMessageW(session.window.hwnd(), WM_SIZE, SIZE_RESTORED, 0);
    D2D1_MATRIX_3X2_F m{};
    session.window.gfx().dc()->GetTransform(&m);
    return m;
  };
  for (int i = 0; i < 4; ++i) {
    auto const m = frame("ar");
    Check(m._11 == -1.0f && m._22 == 1.0f && m._12 == 0.0f && m._21 == 0.0f,
          "every Arabic frame is mirrored exactly once");
  }
  auto const back = frame("en");
  Check(back._11 == 1.0f && back._22 == 1.0f && back._31 == 0.0f,
        "going back to English draws nothing mirrored");
  Check(frame("en")._11 == 1.0f, "and it stays that way");
  Check(frame("ar")._11 == -1.0f, "and Arabic mirrors again");
}

void RtlInput() {
  Session session;
  int clicked = 0;
  auto const left = std::make_shared<Button>(L"Left", [&] { clicked = 1; });
  auto const right = std::make_shared<Button>(L"Right", [&] { clicked = 2; });
  auto const root = std::make_shared<Stack>(false);
  root->add(left);
  root->add(std::make_shared<Spacer>(0.0f, 0.0f, 1.0f));
  root->add(right);
  session.window.setRoot(root);
  RECT client{};
  GetClientRect(session.window.hwnd(), &client);
  float const scale = session.window.scale();
  Layout(*root, static_cast<float>(client.right) / scale,
         static_cast<float>(client.bottom) / scale);
  auto const click = [&](float pixelX, float pixelY) {
    clicked = 0;
    LPARAM const at = MAKELPARAM(static_cast<int>(pixelX), static_cast<int>(pixelY));
    SendMessageW(session.window.hwnd(), WM_MOUSEMOVE, 0, at);
    SendMessageW(session.window.hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, at);
    SendMessageW(session.window.hwnd(), WM_LBUTTONUP, 0, at);
    return clicked;
  };
  Rect const where = left->bounds();
  float const y = (where.y + where.h / 2) * scale;
  float const x = (where.x + where.w / 2) * scale;
  SetLanguage("en");
  Check(click(x, y) == 1, "left to right: the pointer is where the widget is drawn");
  SetLanguage("ar");
  Check(click(static_cast<float>(client.right) - x, y) == 1,
        "right to left: the pointer over the mirrored widget reaches it");
  Check(click(x, y) != 1, "and not where the widget would be without the mirroring");
}

}  // namespace

std::span<const Case> LanguageUiCases() {
  static const std::array cases{Case{.name = "live-switch", .run = LiveSwitch},
                                Case{.name = "text-fits", .run = TextFits},
                                Case{.name = "rtl-text", .run = RtlText},
                                Case{.name = "rtl-mirror-render", .run = RtlMirrorRender},
                                Case{.name = "rtl-frames", .run = RtlFrames},
                                Case{.name = "rtl-input", .run = RtlInput}};
  return cases;
}

}  // namespace vw::tests
