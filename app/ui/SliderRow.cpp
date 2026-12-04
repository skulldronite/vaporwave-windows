#include "ui/Panels.h"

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
        set(m_def);
        if (m_onChange) m_onChange(m_def);
      },
      false, L"Segoe Fluent Icons");
  m_reset->a11y.name = L"Reset " + label;
  m_reset->tooltip = L"Reset";
  head->add(m_reset);
  TextStyle v;
  v.size = 14;
  v.weight = 700;
  v.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
  m_value = std::make_shared<Label>(L"", v);
  m_value->accent = true;
  m_value->width = 64;
  head->add(m_value);
  add(head);
  m_slider = std::make_shared<Slider>();
  m_slider->alwaysShowThumb = true;
  m_slider->height = 24;
  m_slider->a11y.name = label;
  m_slider->onChange = [this](float v, bool final) {
    double x = m_lo + v * (m_hi - m_lo);
    if (m_step > 0) x = m_lo + std::round((x - m_lo) / m_step) * m_step;
    changed(std::clamp(x, m_lo, m_hi), true);
    (void) final;
  };
  add(m_slider);
  set(def);
}
void SliderRow::changed(double x, bool fromUser) {
  m_x = x;
  m_value->setText(m_fmt(x));
  bool const off = std::abs(x - m_def) > m_step * 0.4;
  if (m_reset->visible != off) {
    m_reset->visible = off;
    invalidateLayout();
  }
  m_slider->setValue(static_cast<float>((x - m_lo) / (m_hi - m_lo)));
  if (fromUser && m_onChange) m_onChange(x);
}
void SliderRow::set(double x) {
  changed(std::clamp(x, m_lo, m_hi), false);
}

}  // namespace cr
