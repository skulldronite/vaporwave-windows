// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "ui/Panels.h"
#include "ui/Reveal.h"
#include "ui/VisualizerTuning.h"
#include "ui/Window.h"
namespace vw::tests {
using namespace cr;
namespace {
Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  for (auto const& child : root.children())
    if (auto* found = Named(*child, name)) return found;
  return nullptr;
}
template<class T> T* Kind(Widget& root, std::wstring_view name) {
  if (auto* found = dynamic_cast<T*>(&root); found && root.a11y.name == name) return found;
  for (auto const& child : root.children())
    if (auto* found = Kind<T>(*child, name)) return found;
  return nullptr;
}
void Invoke(Widget& root, std::wstring_view name) {
  auto* button = Named(root, name);
  Check(button != nullptr && button->invokable(), "named production action exists");
  button->invoke();
}
bool ResetShown(Widget& panel, const wchar_t* name) {
  auto* button = Named(panel, name);
  Check(button != nullptr, "reset action exists");
  auto* reveal = dynamic_cast<Reveal*>(button->parent());
  Check(reveal != nullptr, "reset visibility is animated");
  return reveal->isOpen();
}
}
void CompareVisualizerControls(Window& window, Widget& panel) {
  auto& preferences = cr::VisualizerPreferences();
  Check(kVisualizerModes == 2 && preferences.selected == VisualizerMode::Resonance,
        "factory profile is Resonance and only two remain");
  auto pick = [&](VisualizerMode mode) {
    Invoke(panel, VisualizerModeName(LiveVisualizerMode()));
    auto popups = window.uiaPopups();
    Check(popups.size() == 1, "profile dropdown opens");
    Check(popups[0]->children().size() > 0, "profile menu has content");
    Invoke(*popups[0], VisualizerModeName(mode));
  };
  Check(!ResetShown(panel, L"Reset to Factory")
      && !ResetShown(panel, L"Restore Previous Session"), "first visit has no resets");
  auto* flutter = Kind<Slider>(panel, L"Flutter Reduction");
  Check(flutter != nullptr && Kind<Slider>(panel, L"Separation") == nullptr,
        "only production controls remain");
  Near(LiveVisualizerTuning(true).rise, 15, 1e-5);
  Near(LiveVisualizerTuning(true).fall, 115, 1e-5);
  Near(LiveVisualizerTuning(false).fullness, 40, 1e-5);
  flutter->onChange(0.30f, true);
  Check(ResetShown(panel, L"Reset to Factory"), "edit reveals factory reset");
  Check(!ResetShown(panel, L"Restore Previous Session"), "no previous snapshot during first edit");
  CloseVisualizerSession(preferences);
  auto const snapshot = preferences.previous;
  auto* fall = Kind<Slider>(panel, L"Fall");
  fall->onChange(130.0f / 250, true);
  Check(ResetShown(panel, L"Restore Previous Session"), "editing away from snapshot reveals reset");
  fall->onChange(115.0f / 250, true);
  Check(!ResetShown(panel, L"Restore Previous Session"), "returning to snapshot hides reset again");
  flutter->onChange(0.20f, true);
  Check(!ResetShown(panel, L"Reset to Factory")
      && ResetShown(panel, L"Restore Previous Session"), "factory match only hides factory reset");
  Check(preferences.previous == snapshot, "live edits never replace previous-session values");
  Invoke(panel, L"Restore Previous Session");
  Near(LiveVisualizerTuning(true).flutter, 30, 0.001);
  Check(!ResetShown(panel, L"Restore Previous Session"), "restoring snapshot hides its button");
  Invoke(panel, L"Reset to Factory");
  auto dialogs = window.uiaPopups();
  Check(dialogs.size() == 1, "factory reset requires confirmation");
  Invoke(*dialogs[0], L"Cancel");
  Near(LiveVisualizerTuning(true).flutter, 30, 0.001);
  Invoke(panel, L"Reset to Factory");
  dialogs = window.uiaPopups();
  Invoke(*dialogs[0], L"Reset");
  Check(!VisualizerDiffers(LiveVisualizerPreset(), VisualizerFactory(VisualizerMode::Resonance),
                          VisualizerMode::Resonance), "confirmed reset restores both views");
  Check(preferences.previous == snapshot, "factory reset preserves saved fallback");
  preferences.previous = preferences.profiles;
  auto* bars = Kind<Slider>(panel, L"Bars");
  bars->onChange(1, true);
  Near(LiveVisualizerPreset().bars, 4, 1e-5);
  Check(ResetShown(panel, L"Reset to Factory") && ResetShown(panel, L"Restore Previous Session"),
        "both baselines are checked on every bars edit");
  Invoke(panel, L"Reset Bars");
  Near(LiveVisualizerPreset().bars, 1, 1e-5);
  Check(!ResetShown(panel, L"Reset to Factory") && !ResetShown(panel, L"Restore Previous Session"),
        "matching identical baselines hides both buttons");
  for (auto const* name : {L"Rise", L"Fall"}) {
    auto* slider = Kind<Slider>(panel, name);
    slider->arrange({.w = 180, .h = 20});
    slider->onChange(0, true);
    slider->key({.vk = VK_RIGHT});
    Near(slider->value(), 1.0 / 250, 0.00001);
    slider->onChange(1, true);
  }
  Near(LiveVisualizerTuning(true).rise, 250, 0.001);
  Near(LiveVisualizerTuning(false).rise, 20, 0.001);
  pick(VisualizerMode::Alternative);
  Check(Kind<Slider>(panel, L"Height") != nullptr
      && Kind<Slider>(panel, L"Flutter Reduction") == nullptr,
        "Alternative exposes its original four options plus bars");
  Near(LiveVisualizerTuning(true).height, 100, 1e-5);
  Near(LiveVisualizerTuning(true).variation, 1.5, 1e-5);
  Kind<Slider>(panel, L"Height")->onChange(1, true);
  Kind<Slider>(panel, L"Bars")->onChange(0.4f, true);
  auto const alternative = LiveVisualizerPreset();
  pick(VisualizerMode::Resonance);
  Near(LiveVisualizerTuning(true).rise, 250, 0.001);
  Check(preferences.profiles[1] == alternative, "inactive profile retains all preferences");
  Ctl().user.settings.fxVisualizerExpanded = true;
  panel.arrange({.w = 212, .h = 700});
  Near(LiveVisualizerTuning(false).rise, 20, 1e-5);
  Near(Kind<Slider>(panel, L"Rise")->value(), 20.0 / 250, 1e-5);
  Check(preferences.profiles[1] == alternative, "switching view leaves other profile unchanged");
}
}  // namespace vw::tests
