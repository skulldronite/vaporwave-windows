// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/Panels.h"
#include "ui/PresetButton.h"
#include "ui/TempoModes.h"
#include "util/I18n.h"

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
    a11y.name = Tr(L"Edit Playback Presets");
    auto const content = std::make_shared<Stack>(true);
    content->padding = Insets(24);
    content->spacing = 18;
    content->cross = Align::Stretch;
    auto const actions = std::make_shared<Stack>(false);
    actions->spacing = 4;
    auto const saveButton = std::make_shared<IconButton>(
        L"\xE74E", 17.0f, 32.0f, [this] { save(); }, false, L"Segoe Fluent Icons");
    saveButton->a11y.name = saveButton->tooltip = Tr(L"Save Presets");
    auto const closeButton = std::make_shared<IconButton>(
        L"\xE711", 14.0f, 32.0f, [this] { close(); }, false, L"Segoe Fluent Icons");
    closeButton->a11y.name = closeButton->tooltip = Tr(L"Close");
    actions->add(saveButton);
    actions->add(closeButton);
    content->add(SectionHead(L"\xE70F", Tr(L"Playback Presets"), actions));
    content->add(DimLabel(Tr(L"Choose a preset, then adjust its speed and pitch."), 13, 400));
    auto const choices = std::make_shared<PresetRow>();
    choices->gap = 8;
    choices->rowHeight = 40;
    for (int i = 0; i < 4; ++i) {
      auto const button =
          std::make_shared<PresetButton>(TrP(kTempoNames[i]), [this, i] { select(i); });
      button->a11y.name = Fmt(L"Edit {}", TrP(kTempoNames[i]));
      m_buttons.push_back(button);
      choices->add(button);
    }
    content->add(choices);
    auto const format = [](double value) { return std::format(L"{:.2f}x", value); };
    m_speed = std::make_shared<SliderRow>(
        L"\xE916", Tr(L"Preset Speed"), 0.5, 2, 0.05, 0.85, format, [this](double value) {
          m_draft[static_cast<size_t>(m_selected)].speed = static_cast<float>(value);
        });
    m_pitch = std::make_shared<SliderRow>(
        L"\xE8D6", Tr(L"Preset Pitch"), 0.5, 1.5, 0.05, 0.85, format, [this](double value) {
          m_draft[static_cast<size_t>(m_selected)].pitch = static_cast<float>(value);
        });
    m_speed->animatePointerClicks(true);
    m_pitch->animatePointerClicks(true);
    content->add(m_speed);
    content->add(m_pitch);
    m_scroll = std::make_shared<ScrollView>();
    m_scroll->reserveScrollbar = false;
    m_scroll->setContent(content);
    m_content = content;
    add(m_scroll);
    select(0, false);
  }
  Size measure(Size avail) override {
    float const cardWidth = std::min(560.0f, std::max(240.0f, avail.w - 24));
    auto const content = m_content->desired({.w = cardWidth, .h = avail.h});
    return Size{.w = cardWidth, .h = std::min(content.h, std::max(160.0f, avail.h - 24))};
  }
  bool captureKey(const KeyEvent& event) override {
    if (event.vk != VK_ESCAPE) return false;
    close();
    return true;
  }
  void arrange(Rect rect) override {
    m_bounds = rect;
    m_scroll->arrange(localBounds());
  }

 private:
  void close() {
    if (m_draft == Ctl().user.settings.tempoPresets) {
      H()->closePopups();
      return;
    }
    class DiscardCard : public art_detail::ModalCard {
     public:
      DiscardCard() : ModalCard(Tr(L"Discard Changes?"), 400) {}
      std::function<void()> keep;
      bool captureKey(const KeyEvent& event) override {
        if (event.vk != VK_ESCAPE) return false;
        if (keep) keep();
        return true;
      }
    };
    auto const card = std::make_shared<DiscardCard>();
    card->shareModalBackdrop = true;
    card->dimPreviousPopup = true;
    auto const weak = std::weak_ptr<Widget>(shared_from_this());
    auto const keep = [weak] {
      if (auto const editor = weak.lock()) H()->closePopupsAfter(editor.get());
    };
    card->keep = keep;
    card->add(DimLabel(Tr(L"You have unsaved playback preset changes."), 14, 400));
    card->add(art_detail::ButtonRow(
        {std::make_shared<Button>(Tr(L"Keep Editing"), keep),
         std::make_shared<Button>(Tr(L"Discard"), [] { H()->closePopups(); }, true)}));
    H()->showPopup(card, {.x = -1, .y = -1}, true);
  }
  void select(int index, bool animate = true) {
    m_selected = index;
    for (int i = 0; i < 4; ++i)
      m_buttons[static_cast<size_t>(i)]->setActive(i == index);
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
  std::shared_ptr<Stack> m_content;
  int m_selected = 0;
};
}  // namespace

void ShowTempoPresetEditor() {
  H()->showPopup(std::make_shared<TempoEditor>(), Point{.x = -1, .y = -1}, true);
}

}  // namespace cr
