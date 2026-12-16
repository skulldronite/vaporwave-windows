#include "ui/TempoModes.h"

#include "core/App.h"
#include "ui/Panels.h"
#include "ui/PresetButton.h"

#include <algorithm>
#include <format>

namespace cr {

vw::Settings::TempoPreset TempoPresetAt(int index) {
  if (index < 0 || index >= 4) return {};
  return Ctl().user.settings.tempoPresets[static_cast<size_t>(index)];
}

void ApplyTempoPreset(int index) {
  auto const preset = TempoPresetAt(index);
  Ctl().audio.setSpeed(preset.speed);
  Ctl().audio.setPitch(preset.pitch);
  Ctl().user.settings.speed = preset.speed;
  Ctl().user.settings.pitch = preset.pitch;
  Ctl().user.markDirty();
}

namespace {
class TempoEditor final : public Panel {
 public:
  TempoEditor() : Panel(true), m_draft(Ctl().user.settings.tempoPresets) {
    a11y.role = Role::Pane;
    a11y.name = L"Edit playback presets";
    auto const content = std::make_shared<Stack>(true);
    content->padding = Insets(24);
    content->spacing = 18;
    content->cross = Align::Stretch;
    content->add(SectionHead(L"\xE70F", L"Playback presets"));
    content->add(DimLabel(L"Choose a preset, then adjust its speed and pitch.", 13, 400));
    auto const choices = std::make_shared<PresetRow>();
    choices->gap = 8;
    choices->rowHeight = 40;
    for (int i = 0; i < 4; ++i) {
      auto button = std::make_shared<PresetButton>(kTempoNames[i], [this, i] { select(i); });
      button->a11y.name = std::wstring(L"Edit ") + kTempoNames[i];
      m_buttons.push_back(button);
      choices->add(button);
    }
    content->add(choices);
    auto const format = [](double value) { return std::format(L"{:.2f}x", value); };
    m_speed = std::make_shared<SliderRow>(L"\xE916", L"Preset speed", 0.5, 2, 0.01,
        0.85, format, [this](double value) {
          m_draft[static_cast<size_t>(m_selected)].speed = static_cast<float>(value);
        });
    m_pitch = std::make_shared<SliderRow>(L"\xE8D6", L"Preset pitch", 0.5, 1.5, 0.01,
        0.85, format, [this](double value) {
          m_draft[static_cast<size_t>(m_selected)].pitch = static_cast<float>(value);
        });
    content->add(m_speed);
    content->add(m_pitch);
    auto const actions = std::make_shared<WrapRow>();
    actions->hGap = actions->vGap = 8;
    actions->add(std::make_shared<Button>(L"Restore factory defaults", [this] {
      m_draft = vw::Settings::factoryTempo;
      select(m_selected);
    }));
    actions->add(std::make_shared<Button>(L"Cancel", [] { H()->closePopups(); }));
    actions->add(std::make_shared<Button>(L"Save", [this] { save(); }, true));
    content->add(actions);
    m_scroll = std::make_shared<ScrollView>();
    m_scroll->reserveScrollbar = false;
    m_scroll->setContent(content);
    add(m_scroll);
    select(0, false);
  }
  Size measure(Size avail) override {
    return Size{.w = std::min(560.0f, std::max(240.0f, avail.w - 24)),
                .h = std::min(430.0f, std::max(200.0f, avail.h - 24))};
  }
  void arrange(Rect rect) override {
    m_bounds = rect;
    m_scroll->arrange(localBounds());
  }

 private:
  void select(int index, bool animate = true) {
    m_selected = index;
    for (int i = 0; i < 4; ++i) m_buttons[static_cast<size_t>(i)]->setActive(i == index);
    auto const preset = m_draft[static_cast<size_t>(index)];
    auto const factory = vw::Settings::factoryTempo[static_cast<size_t>(index)];
    m_speed->setDefault(factory.speed);
    m_pitch->setDefault(factory.pitch);
    m_speed->set(preset.speed, animate);
    m_pitch->set(preset.pitch, animate);
  }
  void save() {
    int active = -1;
    for (int i = 0; i < 4; ++i) {
      auto const old = TempoPresetAt(i);
      if (IsTempo(Ctl().audio.speed(), Ctl().audio.pitch(), old.speed, old.pitch)) active = i;
    }
    Ctl().user.settings.tempoPresets = m_draft;
    Ctl().user.markDirty();
    if (active >= 0) ApplyTempoPreset(active);
    H()->closePopups();
  }
  std::array<vw::Settings::TempoPreset, 4> m_draft;
  std::vector<std::shared_ptr<PresetButton>> m_buttons;
  std::shared_ptr<SliderRow> m_speed, m_pitch;
  std::shared_ptr<ScrollView> m_scroll;
  int m_selected = 0;
};
}  // namespace

void ShowTempoPresetEditor() {
  H()->showPopup(std::make_shared<TempoEditor>(), Point{.x = -1, .y = -1}, true);
}

}  // namespace cr
