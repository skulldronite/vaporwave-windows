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
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace vw::tests {
namespace {
using namespace cr;

class Session {
 public:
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
    if (IsWindow(window.hwnd())) DestroyWindow(window.hwnd());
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

int g_notified = 0;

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
  OnLanguageChanged([] { ++g_notified; });
  Layout(*shell->root(), 1100, 700);
  Check(HasLabel(*shell->root(), L"Language"), "the settings page starts in English");
  int const before = g_notified;

  ChangeLanguage("es");
  Layout(*shell->root(), 1100, 700);
  Check(session.controller.user.settings.language == "es", "the new language is saved");
  Check(std::string_view(vw::CurrentLanguage().code) == "es", "and in use");
  Check(HasLabel(*shell->root(), L"Idioma"), "the interface was built again in Spanish");
  Check(!HasLabel(*shell->root(), L"Language"), "no English heading is left");
  Check(g_notified == before + 1, "listeners are told once");

  ChangeLanguage("es");
  Check(g_notified == before + 1, "choosing the same language does nothing");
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

std::string Utf8(const std::wstring& text) { return Narrow(text); }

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
    bool const tooWide = !trimmed && label->style.trim && natural.widthIncludingTrailingWhitespace > box.w + 1;
    auto const wrapped = window.text().measure(label->text(), label->style, box.w);
    bool const tooTall = wrapped.height > box.h + 1 && box.h > 0;
    if (tooWide || tooTall)
      out.push_back({place, std::string(tooWide ? "[cut] " : "[tall] ") + Utf8(label->text())});
  } else if (auto const* button = dynamic_cast<Button*>(&node); button != nullptr && box.w > 0) {
    auto const natural = window.text().measure(button->label(), button->style);
    if (natural.widthIncludingTrailingWhitespace + 36 > box.w + 1)
      out.push_back({place, Utf8(button->label())});
  }
  trimmed = trimmed || dynamic_cast<PlayerBar*>(&node) != nullptr;
  for (auto const& child : node.children()) Walk(window, *child, where, index, out, trimmed);
}

std::vector<Finding> Scan(Session& session) {
  std::vector<Finding> out;
  struct Screen {
    const char* name;
    std::shared_ptr<Widget> (*make)();
  };
  static const Screen screens[] = {
      {"settings", [] { return std::static_pointer_cast<Widget>(MakeSettingsPage()); }},
      {"effects", [] { return std::static_pointer_cast<Widget>(MakeFxPage()); }},
      {"albums", [] { return std::static_pointer_cast<Widget>(MakeGroupsPage(0)); }},
      {"playlists", [] { return std::static_pointer_cast<Widget>(MakeGroupsPage(3)); }},
      {"tracks", [] { return std::static_pointer_cast<Widget>(MakeTracksPage(false)); }},
      {"favourites", [] { return std::static_pointer_cast<Widget>(MakeTracksPage(true)); }}};
  for (float const width : {820.0f, 1100.0f, 1500.0f}) {
    Shell const shell(session.window);
    Layout(*shell.root(), width, 700);
    int index = 0;
    Walk(session.window, *shell.root(), "shell@" + std::to_string(int(width)), index, out);
    for (auto const& screen : screens) {
      auto const page = screen.make();
      Layout(*page, width - 100, 640);
      index = 0;
      Walk(session.window, *page, std::string(screen.name) + "@" + std::to_string(int(width)),
           index, out);
    }
  }
  return out;
}

void TextFits() {
  Session session;
  SetLanguage("en");
  std::set<std::string> english;
  for (auto const& finding : Scan(session)) english.insert(finding.where);
  int total = 0;
  for (const Language& language : Languages()) {
    if (std::string_view(language.code) == "en") continue;
    SetLanguage(language.code);
    std::vector<Finding> fresh;
    for (auto const& finding : Scan(session))
      if (!english.contains(finding.where)) fresh.push_back(finding);
    for (auto const& finding : fresh)
      std::cout << "OVERFLOW " << language.code << " " << finding.where << " " << finding.text
                << "\n";
    total += static_cast<int>(fresh.size());
  }
  Check(total == 0, "no translated text is cut off or runs outside its space");
}

}  // namespace

std::span<const Case> LanguageUiCases() {
  static const std::array cases{Case{.name = "live-switch", .run = LiveSwitch},
                                Case{.name = "text-fits", .run = TextFits}};
  return cases;
}

}  // namespace vw::tests
