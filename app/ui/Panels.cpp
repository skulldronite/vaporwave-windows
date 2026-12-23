// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Panels.h"

#include "audio/Dsp.h"
#include "core/Anim.h"
#include "core/App.h"
#include "ui/NetworkVisualizer.h"
#include "ui/VisualizerTuning.h"
#include "ui/VisualizerTuningControls.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace cr {

namespace {
constexpr double kSpectrumFrameMs = 16;  // the live spectrum repaints at about 60 fps at most
}  // namespace

// panels
void Panel::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  Color c = pal.primaryFaint;
  if (level == Container)
    c = pal.high;
  else if (level == High)
    c = pal.highest;
  p.fillRound(r, radius, c);
  if (outline) p.strokeRound(r, radius, 1, pal.primarySoft);
  paintChildren(p);
}
void ClickPanel::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  float const hv = m_hover.value();
  Color const surface = Mix(pal.high, pal.highest, hv);
  Color const light = pal.dark ? Rgb(0xFFFFFF) : Rgb(0);
  p.fillRound(r, radius, Mix(surface, light, hv * 0.015f));
  paintChildren(p);
}
bool ClickPanel::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Leave && m_down) {
    m_down = false;
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Down && e.button == 1) {
    m_down = true;
    H()->capture(this);
    H()->setFocus(this);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Move && m_down) {
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && m_down) {
    m_down = false;
    H()->capture(nullptr);
    invalidate();
    if (localBounds().contains(e.pos) && onClick) onClick();
    return true;
  }
  return false;
}
void ClickPanel::hover(bool on) {
  m_hover.animateTo(on ? 1.0f : 0.0f, 120);
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}
bool ClickPanel::key(const KeyEvent& e) {
  if (e.vk == VK_RETURN || e.vk == VK_SPACE) {
    if (onClick) onClick();
    return true;
  }
  return false;
}

// small pieces
std::shared_ptr<Label> IconGlyph(const wchar_t* glyph, float size, bool accent) {
  TextStyle s;
  s.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                              : L"Segoe MDL2 Assets";
  s.size = size;
  s.trim = false;
  auto l = std::make_shared<Label>(glyph, s, !accent);
  l->accent = accent;
  l->a11y.role = Role::None;
  l->a11y.name.clear();
  return l;
}
std::shared_ptr<Label> DimLabel(const std::wstring& text, float size, int weight) {
  TextStyle s;
  s.size = size;
  s.weight = weight;
  s.trim = false;
  return std::make_shared<Label>(text, s, true);
}
std::shared_ptr<Stack> SectionHead(const wchar_t* glyph, const std::wstring& title,
                                   const std::shared_ptr<Widget>& right) {
  auto row = std::make_shared<Stack>(false);
  row->cross = Align::Center;
  row->spacing = 12;
  row->add(IconGlyph(glyph, 18));
  TextStyle t;
  t.size = 17;
  t.weight = 700;
  t.trim = false;
  auto const l = std::make_shared<Label>(title, t);
  l->flex = 1;
  row->add(l);
  if (right) row->add(right);
  return row;
}
std::shared_ptr<Stack> SwitchRow(const std::wstring& title, const std::wstring& desc, bool on,
                                 std::function<void(bool)> onChange, std::shared_ptr<Switch>* out) {
  auto row = std::make_shared<Stack>(false);
  row->cross = Align::Center;
  row->spacing = 16;
  auto const texts = std::make_shared<Stack>(true);
  texts->flex = 1;
  texts->spacing = 2;
  TextStyle t;
  t.size = 14.5f;
  t.weight = 600;
  t.trim = false;
  TextStyle d;
  d.size = 12.5f;
  d.trim = false;
  texts->add(std::make_shared<Label>(title, t));
  texts->add(std::make_shared<Label>(desc, d, true));
  row->add(texts);
  auto sw = std::make_shared<Switch>(on);
  sw->a11y.name = title;
  sw->onChange = std::move(onChange);
  row->add(sw);
  if (out != nullptr) *out = std::move(sw);
  return row;
}

Pills::Pills(const std::vector<std::wstring>& names, const std::function<void(int)>& onPick)
    : Stack(false) {
  spacing = 8;
  cross = Align::Center;
  for (size_t i = 0; i < names.size(); ++i) {
    int const idx = static_cast<int>(i);
    auto const b = std::make_shared<Button>(
        names[i],
        [this, idx, onPick] {
          select(idx);
          if (onPick) onPick(idx);
        },
        false);
    add(b);
    m_btns.push_back(b);
  }
}
void Pills::select(int i) {
  m_sel = i;
  for (size_t k = 0; k < m_btns.size(); ++k)
    m_btns[k]->setFilled(std::cmp_equal(k, i));
}

// Spectrum: both presentations read the preview-derived count; expansion preserves live levels.
void Spectrum::arrange(Rect rect) {
  m_bounds = rect;
  auto const mode = LiveVisualizerMode();
  int const bars = VisualizerBarCount(VisualizerPreviewWidth(), LiveVisualizerPreset().bars);
  if (barCount() != bars) {
    std::vector<float> levels(static_cast<size_t>(bars));
    for (int i = 0; i < bars; ++i) {
      float const at = (static_cast<float>(i) + 0.5f) * static_cast<float>(barCount()) /
                           static_cast<float>(bars) -
                       0.5f;
      levels[static_cast<size_t>(i)] = SampleVisualizer(m_level, at);
    }
    m_level = std::move(levels);
  }
  if (m_networkFilter.size() != m_level.size() || mode != m_mode)
    m_networkFilter.assign(m_level.size(), 0);
  int const measured = mode == VisualizerMode::Resonance ? 256 : 24;
  m_samples.resize(static_cast<size_t>(measured), 0);
  a11y.description = Fmt(L"{} displayed bars; {} measured frequency ranges", bars, measured);
  m_mode = mode;
}
void Spectrum::paint(Painter& p) {
  double const now = FrameTimeMs();
  float const dt =
      m_last > 0 ? static_cast<float>(std::clamp((now - m_last) / 1000.0, 0.0, 0.1)) : 0.016f;
  m_last = now;
  auto const mode = LiveVisualizerMode();
  if (mode != m_mode ||
      barCount() != VisualizerBarCount(VisualizerPreviewWidth(), LiveVisualizerPreset().bars))
    arrange(m_bounds);
  int const bars = barCount();
  if (bars == 0) return;
  bool const network = mode == VisualizerMode::Resonance;
  bool const playing = HasCtl() && Ctl().audio.playing();
  auto& spec = m_samples;
  if (HasCtl()) {
    if (network)
      Ctl().audio.networkSpectrum(spec.data(), static_cast<int>(spec.size()));
    else
      Ctl().audio.spectrum(spec.data(), static_cast<int>(spec.size()));
  } else
    std::ranges::fill(spec, 0.0f);
  auto const tuning = RenderVisualizerTuning();
  auto const& pal = Pal();
  float const slot = m_bounds.w / static_cast<float>(bars), bw = std::max(1.0f, slot - 4);
  bool moving = false;
  p.pushClip(localBounds());
  for (int i = 0; i < bars; ++i) {
    float const position = (static_cast<float>(i) + 0.5f) * static_cast<float>(spec.size()) /
                               static_cast<float>(bars) -
                           0.5f;
    float const source = network ? NetworkBlendedLevel(spec, i, bars, tuning.blend, tuning.width)
                                 : SampleVisualizer(spec, position);
    float const raw = playing ? std::pow(std::clamp(source, 0.0f, 1.0f), 1.15f) : 0;
    float const target =
        network ? NetworkFlutter(m_networkFilter[static_cast<size_t>(i)], raw, dt, tuning.flutter)
                : raw;
    m_networkFilter[static_cast<size_t>(i)] = target;
    auto& level = m_level[static_cast<size_t>(i)];
    level = VisualizerEnvelope(level, target, dt, tuning);
    if (std::abs(target - level) < 0.003f)
      level = target;
    else
      moving = true;
    float const bh = network ? NetworkHeight(level, m_bounds.h, tuning.fullness)
                             : VisualizerBarHeight(level, m_bounds.h, tuning);
    float const across = static_cast<float>(i) / static_cast<float>(bars - 1);
    bool const gradients = !HasCtl() || Ctl().user.settings.visualizerGradients;
    Color const ink = gradients ? Mix(pal.primary, pal.secondary, across)
                                : Mix(pal.primary, across < 0.5f ? Rgb(0x000000) : Rgb(0xFFFFFF),
                                      0.06f * std::abs(2 * across - 1));
    p.fillRound(Rect{.x = slot * static_cast<float>(i) + 2, .y = m_bounds.h - bh, .w = bw, .h = bh},
                3, WithAlpha(ink, 0.9f * (0.45f + 0.55f * level)));
  }
  p.popClip();
  if (moving || playing)
    H()->requestFrameAfter(kSpectrumFrameMs);
  else
    m_last = 0;
}
float WrapRow::flow(float w, bool place) {
  float x = 0, y = 0, lineH = 0;
  for (auto const& k : m_kids) {
    if (!k->visible) continue;
    Size const d = k->desired(Size{.w = w, .h = 1e6f});
    if (x > 0 && x + d.w > w) {
      x = 0;
      y += lineH + vGap;
      lineH = 0;
    }
    if (place) k->arrange(Rect{.x = x, .y = y, .w = d.w, .h = d.h});
    x += d.w + hGap;
    lineH = std::max(lineH, d.h);
  }
  return y + lineH;
}

// page frame
ColumnPage::ColumnPage(const std::wstring& title, const std::wstring& subtitle, float maxWidth) {
  a11y.name = title;
  auto const head = std::make_shared<Stack>(true);
  head->padding = Insets(0, 22, 0, 4);
  head->spacing = 2;
  TextStyle t;
  t.size = 28;
  t.weight = 700;
  t.trim = false;
  TextStyle s;
  s.size = 13.5f;
  s.trim = false;
  head->add(std::make_shared<Label>(title, t));
  if (!subtitle.empty()) head->add(std::make_shared<Label>(subtitle, s, true));
  column = std::make_shared<Stack>(true);
  column->padding = Insets(28, 0, 28, 36);
  column->spacing = 16;
  column->cross = Align::Stretch;
  column->maxWidth = 1700;
  fold = std::make_shared<FoldGrid>();
  fold->minTwoColumn = 976;  // two columns of at least 480
  fold->singleMax = maxWidth;
  column->add(fold);
  fold->addSection(head, true);  // the title sits in the same centred block as the sections
  scroll = std::make_shared<ScrollView>();
  scroll->flex = 1;
  scroll->setContent(column);
  add(scroll);
}

}  // namespace cr
