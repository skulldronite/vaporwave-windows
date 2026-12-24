// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
// Building blocks shared by the Settings, FX Studio and Files pages: cards, section headings,
// switch rows, pill choices, a labelled slider, the colour picker and the live spectrum.
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/Shell.h"
#include "ui/SpectrumResponse.h"
#include "ui/Widget.h"
#include "util/I18n.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace cr {

// a rounded panel behind its children
class Panel : public Stack {
 public:
  enum class Level : std::uint8_t { Container, High, PrimaryFaint };
  using enum Level;
  explicit Panel(bool vertical, Level level = Container, float radius = 18)
      : Stack(vertical), level(level), radius(radius) {}
  void paint(Painter& p) override;
  Level level;
  float radius;
  bool outline = false;  // a thin accent border (the Files hero)
};

// a Panel that can be clicked (the recent-files rows)
class ClickPanel : public Panel {
 public:
  ClickPanel() : Panel(false, Container, 14) {
    focusable = true;
    a11y.role = Role::Button;
  }
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  void resetInteraction() override {
    m_hover.set(0);
    m_down = false;
  }
  bool key(const KeyEvent& e) override;
  bool invokable() const override { return true; }
  void invoke() override {
    if (onClick) onClick();
  }
  std::function<void()> onClick;

 private:
  AnimatedFloat m_hover{0};
  bool m_down = false;
};

std::shared_ptr<Label> IconGlyph(const wchar_t* glyph, float size, bool accent = true);
std::shared_ptr<Stack> SectionHead(const wchar_t* glyph, const std::wstring& title,
                                   const std::shared_ptr<Widget>& right = nullptr);
std::shared_ptr<Stack> SwitchRow(const std::wstring& title, const std::wstring& desc, bool on,
                                 std::function<void(bool)> onChange,
                                 std::shared_ptr<Switch>* out = nullptr);
std::shared_ptr<Label> DimLabel(const std::wstring& text, float size = 13, int weight = 600);

// a row of choices; the chosen one is filled
class Pills : public Stack {
 public:
  Pills(const std::vector<std::wstring>& names, const std::function<void(int)>& onPick);
  void select(int i);
  std::shared_ptr<Button> last() const { return m_btns.back(); }

 private:
  std::vector<std::shared_ptr<Button>> m_btns;
  int m_sel = -1;
};

// "icon  Label ......... [reset] 1.25x" with the slider underneath
class SliderRow : public Stack {
 public:
  SliderRow(const wchar_t* glyph, const std::wstring& label, double lo, double hi, double step,
            double def, std::function<std::wstring(double)> fmt,
            std::function<void(double)> onChange);
  void set(double x, bool animate = false);  // from code: no callback
  void setDefault(double def);
  void paint(Painter& p) override;
  double value() const { return m_x; }
  void animatePointerClicks(bool enabled) { m_animatePointerClicks = enabled; }

 private:
  void changed(double x, bool fromUser, bool animate = false);
  AnimatedFloat m_display{1}, m_resetPresence{0};
  bool m_initialized = false, m_animatePointerClicks = false;
  std::shared_ptr<Slider> m_slider;
  std::shared_ptr<class AnimatedNumber> m_value;
  std::shared_ptr<IconButton> m_reset;
  double m_lo, m_hi, m_step, m_def, m_x;
  std::function<std::wstring(double)> m_fmt;
  std::function<void(double)> m_onChange;
};

// saturation / brightness square with a hue strip underneath
class ColorPicker : public Widget {
 public:
  ColorPicker();
  Size measure(Size avail) override { return Size{.w = avail.w, .h = kStrip}; }
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void set(float h, float s, float v) {
    hue = h;
    sat = s;
    val = v;
    invalidate();
  }
  float hue = 330, sat = 0.65f, val = 0.85f;
  std::function<void(float h, float s, float v, bool final)> onChange;
  // only the hue is picked: saturation and brightness stay fixed, so no colour can make the app
  // hard to read
  static constexpr float kStrip = 30, kSat = 0.80f, kVal = 0.85f;

 private:
  void drag(Point pos, bool final);
  bool m_dragging = false;
};

// a small round colour sample (preset colours, the chosen colour)
class ColorDot : public Widget {
 public:
  ColorDot(Color c, float size, std::function<void()> click);
  Size measure(Size) override { return Size{.w = m_size, .h = m_size}; }
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override { H()->setCursor(on && onClick ? IDC_HAND : IDC_ARROW); }
  void setColor(Color c) {
    m_c = c;
    invalidate();
  }
  std::function<void()> onClick;

 private:
  Color m_c;
  float m_size;
};

// the live spectrum of what is playing
class Spectrum : public Widget {
 public:
  static constexpr int kBars = 40;
  Spectrum() {
    a11y.role = Role::Image;
    a11y.name = Tr(L"Spectrum of the playing song");
  }
  Size measure(Size avail) override { return Size{.w = avail.w, .h = 232}; }
  void paint(Painter& p) override;
  void arrange(Rect rect) override;
  int barCount() const { return static_cast<int>(m_level.size()); }

 private:
  std::vector<float> m_level = std::vector<float>(kBars, 0);
  std::vector<float> m_samples = std::vector<float>(kBars, 0);
  std::vector<float> m_networkFilter;
  double m_last = 0;
  VisualizerMode m_mode = VisualizerMode::Resonance;
};

// children in a row that wraps onto the next line when it runs out of width (preset buttons)
class WrapRow : public Widget {
 public:
  float hGap = 6, vGap = 6;
  Size measure(Size avail) override { return Size{.w = avail.w, .h = flow(avail.w, false)}; }
  void arrange(Rect r) override {
    m_bounds = r;
    flow(r.w, true);
  }

 private:
  float flow(float w, bool place);
};

// sections that sit in one column when narrow and fold into two side by side when the window is
// wide
class FoldGrid : public Widget {
 public:
  float minTwoColumn = 1000;  // content width from which two columns are used
  bool equalColumnHeights = false;
  bool balanceColumns = false;      // the shorter column grows so both end at the same height
  Widget* balanceTarget = nullptr;  // optional tile receiving the reclaimed column space
  float gap = 16;
  float singleMax = 820;  // the column's width while narrow
  void addSection(std::shared_ptr<Widget> w, bool fullWidth = false, int column = -1) {
    m_span.push_back(fullWidth);
    m_columns.push_back(column);
    add(std::move(w));
  }
  Size measure(Size avail) override { return Size{.w = avail.w, .h = layoutFor(avail.w, false)}; }
  void arrange(Rect r) override {
    m_bounds = r;
    layoutFor(r.w, true);
  }

 private:
  float layoutFor(float w, bool place);
  std::vector<bool> m_span;
  std::vector<int> m_columns;
};

// a page: title + subtitle on top and a scrolling column below
class ColumnPage : public Page {
 public:
  ColumnPage(const std::wstring& title, const std::wstring& subtitle, float maxWidth);
  std::shared_ptr<Stack> column;
  std::shared_ptr<FoldGrid> fold;  // the sections go in here
  std::shared_ptr<ScrollView> scroll;
};

}  // namespace cr
