// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// FX Studio: the live spectrum, tempo and pitch (with presets and a link), and the 10-band
// equaliser.
#include "core/App.h"
#include "ui/AnimatedNumber.h"
#include "ui/EqPresetIcons.h"
#include "ui/EqUserPresets.h"
#include "ui/FxExpansion.h"
#include "ui/FxLayout.h"
#include "ui/Panels.h"
#include "ui/PresetButton.h"
#include "ui/TempoModes.h"
#include "ui/VisualizerTuning.h"
#include "util/I18n.h"

#include <cmath>
#include <format>
#include <utility>

namespace cr {

namespace {

struct EqPreset {
  const wchar_t* name;
  EqIcon icon;
  float g[10];
};
constexpr EqPreset kEq[] = {
    {.name = TrNoop(L"Flat"), .icon = EqIcon::Flat, .g = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {.name = TrNoop(L"Bass Boost"), .icon = EqIcon::Bass, .g = {6, 5, 4, 2, 1, 0, 0, 0, 0, 0}},
    {.name = TrNoop(L"Treble Boost"), .icon = EqIcon::Treble, .g = {0, 0, 0, 0, 0, 1, 2, 4, 5, 6}},
    {.name = TrNoop(L"Vocal"), .icon = EqIcon::Vocal, .g = {-2, -2, -1, 1, 3, 4, 3, 1, 0, -1}},
    {.name = TrNoop(L"Rock"), .icon = EqIcon::Rock, .g = {5, 4, 2, -1, -2, -1, 2, 3, 4, 5}},
    {.name = TrNoop(L"Pop"), .icon = EqIcon::Pop, .g = {-1, 1, 3, 4, 3, 0, -1, -1, 1, 2}},
    {.name = TrNoop(L"Electronic"),
     .icon = EqIcon::Electronic,
     .g = {5, 4, 1, 0, -2, 2, 1, 1, 4, 5}},
    {.name = TrNoop(L"Classical"),
     .icon = EqIcon::Classical,
     .g = {0, 0, 0, 0, 0, 0, -3, -3, -3, -5}},
};

std::shared_ptr<Panel> MakeCard(float spacing = 14) {
  auto c = std::make_shared<Panel>(true);
  c->padding = Insets(22, 18, 22, 20);
  c->spacing = spacing;
  c->cross = Align::Stretch;
  return c;
}

class FxPage : public ColumnPage {
 public:
  FxPage() : ColumnPage(Tr(L"FX Studio"), L"", 1020), m_spectrum(std::make_shared<Spectrum>()) {
    fold->minTwoColumn = 0;
    fold->equalColumnHeights = true;
    m_spectrum->height = 180;
    m_visualCard = MakeVisualizerCard(m_spectrum, [this] { m_expansion->toggle(); });
    m_expansion = std::make_unique<FxExpansion>(*m_visualCard);
    fold->addSection(m_visualCard, true);
    buildTempoPitch();
    buildEq();
    syncFromEngine();
  }

  void arrange(Rect r) override {
    m_bounds = r;
    FxExpansion::prepare(*this);
    FxLayout{.page = this,
             .visualCard = m_visualCard.get(),
             .tempoCard = m_tempoCard.get(),
             .eqCard = m_eqCard.get(),
             .spectrum = m_spectrum.get(),
             .tempoRow = m_tempoRow.get(),
             .tempoButtons = &m_tempoButtons,
             .tempo = m_tempo.get(),
             .pitch = m_pitch.get(),
             .bars = &m_bars,
             .values = &m_vals,
             .frequencies = &m_frequencies}
        .arrange(r);
    SetVisualizerPreviewWidth(m_spectrum->bounds().w);
    m_expansion->arrange(*this, r);
  }
  void paint(Painter& painter) override { m_expansion->paint(*this, painter); }
  Widget* hitTest(Point point) override {
    if (auto* hit = m_expansion->hitTest(point)) return hit;
    return m_expansion->amount() > 0.001f ? this : ColumnPage::hitTest(point);
  }

  void shown() override { syncFromEngine(); }
  void tick() override {
    // the Now Playing quick buttons can change tempo / pitch behind our back
    if (Ctl().audio.speed() != m_lastSpeed || Ctl().audio.pitch() != m_lastPitch ||
        Ctl().user.settings.tempoPresets != m_seenPresets)
      syncTempo();
    syncPresets();
  }

 private:
  void buildTempoPitch() {
    auto const card = MakeCard(18);
    m_tempoCard = card;
    // the link between the two sliders is one chain icon in the header (accent = linked)
    m_link = std::make_shared<IconButton>(
        L"\xE71B", 17.0f, 30.0f,
        [this] {
          Ctl().user.settings.linkSpeedPitch = !Ctl().user.settings.linkSpeedPitch;
          Ctl().user.markDirty();
          syncLink();
        },
        false, L"Segoe Fluent Icons");
    m_link->setNoShrink();  // a toggle: it only changes colour, it does not wobble
    syncLink();
    auto const tools = std::make_shared<Stack>(false);
    tools->spacing = 4;
    auto const edit = std::make_shared<IconButton>(
        L"\xE70F", 16.0f, 30.0f, [] { ShowTempoPresetEditor(); }, false, L"Segoe Fluent Icons");
    edit->a11y.name = Tr(L"Edit Playback Presets");
    edit->tooltip = Tr(L"Edit Playback Presets");
    tools->add(edit);
    tools->add(m_link);
    card->add(SectionHead(L"\xE945", Tr(L"Tempo & Pitch"), tools));
    m_tempoRow = std::make_shared<PresetRow>();
    for (int i = 0; i < 5; ++i) {
      int const index = TempoChipPreset(i);
      auto const button = std::make_shared<PresetButton>(
          index < 0 ? Tr(L"Normal") : TrP(kTempoNames[index]), [this, index] {
            m_referencePreset = index;
            ApplyTempoPreset(index);
            syncTempo();
          });
      button->inactiveWeight = 550;
      m_tempoRow->add(button);
      m_tempoButtons.push_back(button);
    }
    card->add(m_tempoRow);
    auto const fmt = [](double v) { return std::format(L"{:.2f}x", v); };
    m_tempo = std::make_shared<SliderRow>(
        L"\xE916", Tr(L"Speed"), 0.5, 2.0, 0.05, 1.0, fmt, [this](double v) {
          applySpeedPitch(static_cast<float>(v),
                          linked() ? static_cast<float>(v) : Ctl().audio.pitch(), true);
        });
    m_pitch = std::make_shared<SliderRow>(
        L"\xE8D6", Tr(L"Pitch"), 0.5, 1.5, 0.05, 1.0, fmt, [this](double v) {
          applySpeedPitch(linked() ? static_cast<float>(v) : Ctl().audio.speed(),
                          static_cast<float>(v), true);
        });
    m_tempo->animatePointerClicks(true);
    m_pitch->animatePointerClicks(true);
    card->add(m_tempo);
    card->add(m_pitch);
    fold->addSection(card);
  }

  static bool linked() { return Ctl().user.settings.linkSpeedPitch; }

  void syncLink() {
    bool const on = linked();
    m_link->setActive(on);
    m_link->a11y.name = on ? Tr(L"Speed and pitch linked") : Tr(L"Speed and pitch not linked");
    m_link->tooltip = on ? Tr(L"Linked: Moving one slider moves the other. Click to unlink.")
                         : Tr(L"Not linked: Speed and pitch move separately. Click to link.");
  }

  void applySpeedPitch(float speed, float pitch, bool animate) {
    speed = std::clamp(speed, 0.5f, 2.0f);
    pitch = std::clamp(pitch, 0.5f, 1.5f);
    Ctl().audio.setSpeed(speed);
    Ctl().audio.setPitch(pitch);
    Ctl().user.settings.speed = speed;
    Ctl().user.settings.pitch = pitch;
    Ctl().user.markDirty();
    syncTempo(animate);
  }
  void syncTempo(bool animate = true) {
    m_seenPresets = Ctl().user.settings.tempoPresets;
    m_lastSpeed = Ctl().audio.speed();
    m_lastPitch = Ctl().audio.pitch();
    int active = -1;
    for (int i = 0; i < 5; ++i) {
      auto const preset = TempoPresetAt(TempoChipPreset(i));
      if (IsTempo(m_lastSpeed, m_lastPitch, preset.speed, preset.pitch)) active = i;
    }
    if (active >= 0) m_referencePreset = TempoChipPreset(active);
    auto const reference = TempoPresetAt(m_referencePreset);
    m_tempo->setDefault(reference.speed);
    m_pitch->setDefault(reference.pitch);
    m_tempo->set(m_lastSpeed, animate);
    m_pitch->set(m_lastPitch, animate);
    for (int i = 0; std::cmp_less(i, m_tempoButtons.size()); ++i)
      m_tempoButtons[static_cast<size_t>(i)]->setActive(i == active);
  }

  void buildEq() {
    auto const card = MakeCard(18);
    m_eqCard = card;
    m_eqSwitch = std::make_shared<Switch>(Ctl().audio.eqEnabled());
    m_eqSwitch->a11y.name = Tr(L"Equaliser on");
    m_eqSwitch->onChange = [this](bool on) { setEqEnabled(on); };
    auto const presets = std::make_shared<WrapRow>();
    presets->hGap = 2;
    for (const EqPreset& p : kEq) {
      const EqPreset* pp = &p;
      auto const b = std::make_shared<EqPresetButton>(p.icon, [this, pp] {
        for (int i = 0; i < 10; ++i)
          setBand(i, pp->g[i]);
        m_customMode = false;
        setEqEnabled(true);
      });
      b->a11y.name = TrP(p.name);
      b->tooltip = TrP(p.name);
      b->width = b->height = 32;
      presets->add(b);
      m_presets.push_back(b);
    }
    m_custom = std::make_shared<EqPresetButton>(EqIcon::Custom, [this] { showMyPresets(); });
    m_custom->width = m_custom->height = 32;
    m_custom->a11y.name = Tr(L"My equaliser presets");
    m_custom->tooltip = Tr(L"My presets");
    presets->add(m_custom);
    card->add(std::make_shared<FxEqHeader>(presets, m_eqSwitch));

    auto const bands = std::make_shared<Stack>(false);
    bands->cross = Align::Stretch;
    for (int i = 0; i < vw::AudioEngine::kEqBands; ++i) {
      auto const one = std::make_shared<Stack>(true);
      one->flex = 1;
      one->spacing = 6;
      one->cross = Align::Center;
      TextStyle vs;
      vs.size = 12;
      vs.weight = 650;
      vs.align = DWRITE_TEXT_ALIGNMENT_CENTER;
      auto const val = std::make_shared<AnimatedNumber>(vs);
      val->accent = true;
      val->width = 48;
      one->add(val);
      auto const bar = std::make_shared<Slider>();
      bar->vertical = true;
      bar->animateSteps = true;
      bar->alwaysShowThumb = true;
      bar->width = 28;
      bar->height = 132;
      bar->step = 0.5f / 24.0f;
      float f = vw::AudioEngine::eqFrequency(i);
      std::wstring lbl;
      if (f >= 10000)
        lbl = std::format(L"{:.0f}k", f / 1000.0f);
      else if (f >= 1000)
        lbl = std::format(L"{:.1f}k", f / 1000.0f);
      else
        lbl = std::format(L"{:.0f}", f);
      bar->a11y.name = Fmt(L"Equaliser band {} Hz", lbl);
      int const band = i;
      bar->onChange = [this, band](float v, bool) {
        float const db = std::round((v * 24.0f - 12.0f) * 2.0f) / 2.0f;
        setBand(band, db);
        if (!Ctl().audio.eqEnabled()) setEqEnabled(true);
      };
      one->add(bar);
      TextStyle fs;
      fs.size = 11.5f;
      fs.align = DWRITE_TEXT_ALIGNMENT_CENTER;
      auto const fl = std::make_shared<Label>(lbl, fs, true);
      fl->width = 48;
      one->add(fl);
      m_frequencies.push_back(fl);
      bands->add(one);
      m_bars.push_back(bar);
      m_vals.push_back(val);
    }
    card->add(bands);
    fold->addSection(card);
  }

  void setBand(int i, float db) {
    db = std::round(std::clamp(db, -12.0f, 12.0f) * 2) / 2;
    if (std::abs(db) < .05f) db = 0;
    Ctl().audio.setEqGain(i, db);
    Ctl().user.settings.eqGains[static_cast<size_t>(i)] = db;
    Ctl().user.markDirty();
    showBand(i, db);
  }
  void showBand(int i, float db) {
    if (std::abs(db) < .05f) db = 0;
    auto const slot = static_cast<size_t>(i);
    m_bars[slot]->animateValue((db + 12.0f) / 24.0f, m_bars[slot]->dragging() ? 100.f : 220.f);
    auto const value = std::static_pointer_cast<AnimatedNumber>(m_vals[slot]);
    value->setNumberText(db > 0 ? std::format(L"+{:.1f}", db) : std::format(L"{:.1f}", db), true);
  }
  void syncPresets() {
    bool anyBuiltIn = false;
    for (size_t preset = 0; preset < m_presets.size(); ++preset) {
      bool selected = Ctl().audio.eqEnabled() && !m_customMode;
      for (int band = 0; band < vw::AudioEngine::kEqBands; ++band)
        selected = selected && std::abs(Ctl().audio.eqGain(band) - kEq[preset].g[band]) < 0.05f;
      m_presets[preset]->setActive(selected);
      anyBuiltIn = anyBuiltIn || selected;
    }
    // any sound that is not one of the built-in presets is a custom one
    bool const custom = Ctl().audio.eqEnabled() && !anyBuiltIn;
    m_custom->setActive(custom);
    EqGains gains{};
    for (size_t band = 0; band < gains.size(); ++band)
      gains[band] = Ctl().audio.eqGain(static_cast<int>(band));
    std::wstring const name = EqPresetName(gains);
    m_custom->tooltip = custom && !name.empty() ? Fmt(L"My presets: {}", name) : Tr(L"My presets");
  }
  void showMyPresets() {
    EqGains now{};
    for (int band = 0; band < vw::AudioEngine::kEqBands; ++band)
      now[static_cast<size_t>(band)] = Ctl().audio.eqGain(band);
    ShowEqPresetMenu(m_custom->toWindow(Point{.x = 0, .y = m_custom->bounds().h + 4}), now,
                     [this](const EqGains& gains) {
                       for (int band = 0; band < vw::AudioEngine::kEqBands; ++band)
                         setBand(band, gains[static_cast<size_t>(band)]);
                       m_customMode = true;
                       setEqEnabled(true);
                     });
  }
  void setEqEnabled(bool on) {
    Ctl().audio.setEqEnabled(on);
    Ctl().user.settings.eqEnabled = on;
    Ctl().user.markDirty();
    m_eqSwitch->set(on);
    syncPresets();
  }

  void syncFromEngine() {
    syncTempo(false);
    for (int i = 0; i < 10; ++i)
      showBand(i, Ctl().audio.eqGain(i));
    m_eqSwitch->set(Ctl().audio.eqEnabled(), false);
    syncLink();
    syncPresets();
  }

  std::shared_ptr<Panel> m_visualCard, m_tempoCard, m_eqCard;
  std::shared_ptr<PresetRow> m_tempoRow;
  std::vector<std::shared_ptr<PresetButton>> m_tempoButtons;
  std::vector<std::shared_ptr<Label>> m_frequencies;
  std::shared_ptr<Spectrum> m_spectrum;
  std::unique_ptr<FxExpansion> m_expansion;
  std::array<vw::Settings::TempoPreset, 4> m_seenPresets{};
  std::shared_ptr<SliderRow> m_tempo, m_pitch;
  std::shared_ptr<IconButton> m_link;
  std::shared_ptr<Switch> m_eqSwitch;
  std::vector<std::shared_ptr<IconButton>> m_presets;
  std::shared_ptr<EqPresetButton> m_custom;
  bool m_customMode = false;  // a saved sound was chosen, including one matching a built-in
  std::vector<std::shared_ptr<Slider>> m_bars;
  std::vector<std::shared_ptr<Label>> m_vals;
  float m_lastSpeed = -1, m_lastPitch = -1;
  int m_referencePreset = -1;
};

}  // namespace

std::shared_ptr<Page> MakeFxPage() {
  return std::make_shared<FxPage>();
}

}  // namespace cr
