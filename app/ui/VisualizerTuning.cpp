// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/VisualizerTuning.h"

#include "core/App.h"
#include "ui/Reveal.h"
#include "ui/VisualizerTuningControls.h"
#include "util/I18n.h"

#include <format>
namespace cr {
namespace {
class ProfileButton final : public Button {
 public:
  explicit ProfileButton(std::function<void()> click)
      : Button(Tr(L"Resonance"), std::move(click)) {}
  void setOpen(bool open) {
    m_open.animateTo(open ? 1.0f : 0.0f, 180);
    invalidate();
  }
  void paint(Painter& p) override {
    Button::paint(p);
    p.save();
    p.translate(bounds().w - 23, bounds().h / 2 - 3);
    p.rotate(180 * m_open.value(), 5, 3);
    p.fillPolygon({{.x = 0, .y = 1.5f},
                   {.x = 1.5f, .y = 0},
                   {.x = 5, .y = 3.5f},
                   {.x = 8.5f, .y = 0},
                   {.x = 10, .y = 1.5f},
                   {.x = 5, .y = 6.5f}},
                  Pal().textDim);
    p.restore();
  }

 private:
  AnimatedFloat m_open{0};
};
class TuningPanel final : public Panel {
 public:
  TuningPanel() : Panel(true, High) {
    a11y.name = Tr(L"Visualizer Tuner");
    auto const content = std::make_shared<Stack>(true);
    content->padding = Insets(12);
    content->spacing = 10;
    content->cross = Align::Stretch;
    auto const title = DimLabel(Tr(L"Visualizer Tuner"), 16, 700);
    title->dim = false;
    content->add(title);
    m_profile = std::make_shared<ProfileButton>([this] { chooseProfile(); });
    m_profile->height = 34;
    m_profile->tooltip = Tr(L"Choose a visualizer profile");
    content->add(m_profile);
    m_view = DimLabel(L"", 11, 400);
    content->add(m_view);
    m_controls = std::make_shared<Stack>(true);
    m_controls->spacing = 8;
    m_controls->cross = Align::Stretch;
    content->add(m_controls);
    auto const factory =
        std::make_shared<Button>(Tr(L"Reset to Factory"), [this] { confirmFactory(); });
    auto const previous = std::make_shared<Button>(Tr(L"Restore Previous Session"), [this] {
      auto& p = VisualizerPreferences();
      if (!p.hasPrevious) return;
      auto const i = static_cast<size_t>(p.selected);
      p.profiles[i] = p.previous[i];
      SaveVisualizerEdit();
      sync();
    });
    previous->tooltip = Tr(L"Restore this profile as it was when the app last closed");
    m_factory = std::make_shared<Reveal>(factory);
    m_previous = std::make_shared<Reveal>(previous);
    content->add(m_factory);
    content->add(m_previous);
    m_scroll = std::make_shared<ScrollView>();
    m_scroll->reserveScrollbar = false;
    m_scroll->setContent(content);
    add(m_scroll);
    sync();
  }
  bool present(bool on) {
    if (on != m_presented) {
      m_presented = on;
      m_presence.animateTo(on ? 1.0f : 0.0f, 220);
    }
    visible = on || m_presence.value() > 0.001f;
    a11y.exposed = on;
    return visible;
  }
  void arrange(Rect r) override {
    m_bounds = r;
    sync();
    m_scroll->arrange(localBounds());
  }
  void paint(Painter& p) override {
    refreshResets();
    bool const factoryMoving = m_factory->update();
    bool const previousMoving = m_previous->update();
    bool const moving = factoryMoving || previousMoving;
    float const amount = m_presence.value();
    if (moving || m_presence.moving()) invalidateLayout();
    p.pushClip(localBounds());
    p.pushOpacity(amount, localBounds());
    p.save();
    p.translate(-12 * (1 - amount), 0);
    Panel::paint(p);
    p.restore();
    p.popOpacity();
    p.popClip();
  }

 private:
  static bool preview() { return !HasCtl() || !Ctl().user.settings.fxVisualizerExpanded; }
  void refreshResets() {
    auto const& p = VisualizerPreferences();
    auto const i = static_cast<size_t>(p.selected);
    m_factory->setOpen(
        vw::VisualizerDiffers(p.profiles[i], vw::VisualizerFactory(p.selected), p.selected));
    m_previous->setOpen(p.hasPrevious &&
                        vw::VisualizerDiffers(p.profiles[i], p.previous[i], p.selected));
  }
  void confirmFactory() {
    auto const profile = LiveVisualizerMode();
    auto const weak = weak_from_this();
    ShowDialog(Tr(L"Reset visualizer profile?"),
               Fmt(L"Reset all preview and full-screen settings for {} to factory defaults?",
                   VisualizerModeName(profile)),
               {{.label = Tr(L"Cancel"), .primary = false, .onClick = nullptr},
                {.label = Tr(L"Reset"), .primary = true, .onClick = [weak, profile] {
                   if (auto const widget = weak.lock()) {
                     VisualizerPreferences().profiles[static_cast<size_t>(profile)] =
                         vw::VisualizerFactory(profile);
                     SaveVisualizerEdit();
                     dynamic_cast<TuningPanel&>(*widget).sync();
                   }
                 }}});
  }
  void chooseProfile() {
    std::vector<MenuItem> items;
    auto const weak = weak_from_this();
    for (auto const mode : {VisualizerMode::Resonance, VisualizerMode::Alternative}) {
      MenuItem item;
      item.label = VisualizerModeName(mode);
      item.onClick = [weak, mode] {
        if (auto const widget = weak.lock()) {
          LiveVisualizerMode() = mode;
          if (HasCtl()) Ctl().user.markDirty();
          dynamic_cast<TuningPanel&>(*widget).sync();
          invalidateLayout();
        }
      };
      item.checked = LiveVisualizerMode() == mode;
      items.push_back(std::move(item));
    }
    m_profile->setOpen(true);
    std::weak_ptr<ProfileButton> const arrow = m_profile;
    MenuOptions options;
    options.compact = true;
    options.onClose = [arrow] {
      if (auto const button = arrow.lock()) button->setOpen(false);
    };
    ShowMenu(items, m_profile->toWindow(Point{.y = m_profile->bounds().h + 4}), std::move(options));
  }
  void bind(const std::wstring& name, double low, double high, double step,
            float VisualizerTuning::* field, std::function<std::wstring(double)> format) {
    auto const mode = LiveVisualizerMode();
    bool const previewView = preview();
    auto const row = MakeTuningRow(
        name, low, high, step, VisualizerDefaults(mode, previewView).*field, std::move(format),
        [this, mode, previewView, field](double value) {
          VisualizerPreferences().profiles[static_cast<size_t>(mode)].views[previewView ? 0 : 1].*
              field = static_cast<float>(value);
          SaveVisualizerEdit();
          refreshResets();
        });
    row->set(LiveVisualizerTuning(previewView).*field, false);
    m_controls->add(row);
    m_bindings.push_back({.row = row, .field = field});
  }
  void buildControls() {
    m_controls->clearChildren();
    m_bindings.clear();
    auto const percent = [](double v) { return std::format(L"{:.0f}%", v); };
    auto const ms = [](double v) { return Fmt(L"{:.0f} ms", v); };
    bool const resonance = LiveVisualizerMode() == VisualizerMode::Resonance;
    if (resonance) {
      bind(Tr(L"Flutter Reduction"), 0, 100, 1, &VisualizerTuning::flutter, percent);
      bind(Tr(L"Fullness"), 0, 100, 1, &VisualizerTuning::fullness, percent);
    } else {
      bind(Tr(L"Height"), 20, 200, 1, &VisualizerTuning::height, percent);
      bind(Tr(L"Variation"), 0.5, 3, 0.01, &VisualizerTuning::variation,
           [](double v) { return std::format(L"{:.2f}", v); });
    }
    bind(Tr(L"Rise"), 0, resonance ? 250 : 300, 1, &VisualizerTuning::rise, ms);
    bind(Tr(L"Fall"), 0, resonance ? 250 : 400, 1, &VisualizerTuning::fall, ms);
    m_bars = MakeTuningRow(
        Tr(L"Bars"), 0.25, 4, 0.01, 1,
        [](double v) {
          return Fmt(L"{:.2f}× · {} bars", v,
                     VisualizerBarCount(VisualizerPreviewWidth(), static_cast<float>(v)));
        },
        [this](double value) {
          LiveVisualizerPreset().bars = static_cast<float>(value);
          SaveVisualizerEdit();
          refreshResets();
        });
    m_bars->children()[0]->children().back()->width = 126;
    m_bars->set(LiveVisualizerPreset().bars, false);
    m_controls->add(m_bars);
    if (resonance) {
      bind(Tr(L"Neighbour Blend"), 0, 150, 1, &VisualizerTuning::blend, percent);
      bind(Tr(L"Blend Width"), 0, 8, 1, &VisualizerTuning::width, [](double v) {
        return v == 0 ? std::wstring(Tr(L"Off"))
                      : std::format(L"{:.0f} {}", v, v == 1 ? L"bar" : L"bars");
      });
    }
  }
  void sync() {
    bool const previewView = preview();
    auto const mode = LiveVisualizerMode();
    if (!m_bars || mode != m_mode || previewView != m_small) {
      m_mode = mode;
      m_small = previewView;
      buildControls();
    }
    if (m_profile->a11y.name != VisualizerModeName(mode))
      m_profile->setLabel(VisualizerModeName(mode));
    m_profile->a11y.name = VisualizerModeName(mode);
    m_view->setText(previewView ? Tr(L"Preview") : Tr(L"Full Screen"));
    for (auto const& binding : m_bindings)
      binding.row->set(LiveVisualizerTuning(previewView).*binding.field);
    m_bars->set(LiveVisualizerPreset().bars);
    refreshResets();
  }
  struct Binding {
    std::shared_ptr<SliderRow> row;
    float VisualizerTuning::* field = nullptr;
  };
  std::vector<Binding> m_bindings;
  std::shared_ptr<ScrollView> m_scroll;
  std::shared_ptr<Stack> m_controls;
  std::shared_ptr<ProfileButton> m_profile;
  std::shared_ptr<Label> m_view;
  std::shared_ptr<SliderRow> m_bars;
  std::shared_ptr<Reveal> m_factory, m_previous;
  VisualizerMode m_mode = VisualizerMode::Resonance;
  bool m_small = false, m_presented = false;
  AnimatedFloat m_presence{0};
};
}  // namespace
std::shared_ptr<Widget> MakeVisualizerTuningPanel() {
  return std::make_shared<TuningPanel>();
}
bool PresentVisualizerTuner(Widget& panel, bool open) {
  return dynamic_cast<TuningPanel&>(panel).present(open);
}
}  // namespace cr
