// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AnimatedNumber.h"
#include "ui/Panels.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cr {
// slider row
SliderRow::SliderRow(const wchar_t* glyph, const std::wstring& label, double lo, double hi,
                     double step, double def, std::function<std::wstring(double)> fmt,
                     std::function<void(double)> onChange)
    : Stack(true),
      m_lo(lo),
      m_hi(hi),
      m_step(step),
      m_def(def),
      m_x(def),
      m_fmt(std::move(fmt)),
      m_onChange(std::move(onChange)) {
  spacing = 6;
  cross = Align::Stretch;
  auto const head = std::make_shared<Stack>(false);
  head->cross = Align::Center;
  head->spacing = 10;
  head->add(IconGlyph(glyph, 16));
  TextStyle t;
  t.size = 14.5f;
  t.weight = 600;
  auto const l = std::make_shared<Label>(label, t);
  l->flex = 1;
  head->add(l);
  m_reset = std::make_shared<IconButton>(
      L"\xE72C", 12.0f, 30.0f,
      [this] {
        set(m_def, true);
        if (m_onChange) m_onChange(m_def);
      },
      false, L"Segoe Fluent Icons");
  m_reset->a11y.name = Fmt(L"Reset {}", label);
  m_reset->tooltip = Tr(L"Reset");
  head->add(m_reset);
  TextStyle v;
  v.size = 14;
  v.weight = 700;
  v.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
  m_value = std::make_shared<AnimatedNumber>(v);
  m_value->accent = true;
  m_value->width = 64;
  head->add(m_value);
  add(head);
  m_slider = std::make_shared<Slider>();
  if (step > 0) m_slider->step = static_cast<float>(step / (hi - lo));
  m_slider->alwaysShowThumb = true;
  m_slider->animateSteps = true;
  m_slider->height = 24;
  m_slider->a11y.name = label;
  m_slider->onChange = [this](float v, bool final) {
    double x = m_lo + v * (m_hi - m_lo);
    if (m_step > 0) x = m_lo + std::round((x - m_lo) / m_step) * m_step;
    changed(std::clamp(x, m_lo, m_hi), true, m_animatePointerClicks);
    (void) final;
  };
  add(m_slider);
  set(def);
}
void SliderRow::changed(double x, bool fromUser, bool animate) {
  if (m_initialized && std::abs(x - m_x) < 1e-7 && (m_animatePointerClicks || !fromUser)) return;
  m_x = x;
  bool const off = std::abs(x - m_def) > m_step * 0.4;
  if (m_initialized)
    m_resetPresence.animateTo(off ? 1.0f : 0.0f, 220);
  else
    m_resetPresence.set(off ? 1.0f : 0.0f);
  bool const smooth = animate && m_initialized;
  if (!m_animatePointerClicks) {
    if (smooth)
      m_display.animateTo(static_cast<float>(x), 300);
    else
      m_display.set(static_cast<float>(x));
  }
  m_initialized = true;
  m_reset->setEnabled(off || m_resetPresence.value() > 0.001f);
  m_reset->setPresence(m_resetPresence.value());
  m_reset->a11y.exposed = off;
  if (m_animatePointerClicks) {
    m_value->setNumberText(m_fmt(x));
    auto const target = static_cast<float>((x - m_lo) / (m_hi - m_lo));
    if (smooth)
      m_slider->animateValue(target, fromUser ? 100.f : 220.f);
    else
      m_slider->setValue(target);
  } else {
    m_value->setTextNoLayout(m_fmt(m_display.value()));
    m_slider->setValue(static_cast<float>((m_display.value() - m_lo) / (m_hi - m_lo)));
  }
  if (fromUser && m_onChange) m_onChange(x);
}
void SliderRow::set(double x, bool animate) {
  changed(std::clamp(x, m_lo, m_hi), false, animate);
}
void SliderRow::setDefault(double def) {
  if (m_def == def) return;
  m_def = def;
  bool const off = std::abs(m_x - m_def) > m_step * 0.4;
  m_resetPresence.animateTo(off ? 1.0f : 0.0f, 220);
  m_reset->a11y.exposed = off;
  m_reset->setEnabled(off || m_resetPresence.value() > 0.001f);
}
void SliderRow::paint(Painter& p) {
  m_value->plain = !m_animatePointerClicks;
  if (m_animatePointerClicks)
    m_value->setNumberText(m_fmt(m_x));
  else {
    m_value->setTextNoLayout(m_fmt(m_display.value()));
    m_slider->setValue(static_cast<float>((m_display.value() - m_lo) / (m_hi - m_lo)));
  }
  m_reset->setPresence(m_resetPresence.value());
  if (m_resetPresence.value() <= 0.001f && m_resetPresence.target() == 0)
    m_reset->setEnabled(false);
  Stack::paint(p);
}

}  // namespace cr
