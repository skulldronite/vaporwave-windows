// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/Controls.h"
#include "ui/MatIcons.h"
#include "ui/TempoModes.h"
#include "util/I18n.h"

#include <array>

namespace cr {
namespace {
// Shared by both players for this app session, including while Normal is selected.
std::array<int, 2>& Choices() {
  static std::array<int, 2> value{0, 3};
  return value;
}

bool Matches(int index) {
  auto const mode = TempoPresetAt(index);
  return IsTempo(Ctl().audio.speed(), Ctl().audio.pitch(), mode.speed, mode.pitch);
}

class TempoChevron final : public IconButton {
 public:
  explicit TempoChevron(std::function<void()> click)
      : IconButton(mat::KeyboardArrowDown, 12, 14, std::move(click)) {
    setPlain();
    setNoShrink();
  }
  void setOpen(bool open) {
    m_open.animateTo(open ? 1.0f : 0.0f, 220);
    invalidate();
  }

 protected:
  void paintGlyph(Painter& p, Rect r, Color ink) override {
    p.save();
    // Closed points toward the menu above; open points down to indicate collapse.
    p.rotate(180 * (1 - m_open.value()), r.w / 2, r.h / 2);
    IconButton::paintGlyph(p, r, ink);
    p.restore();
  }

 private:
  AnimatedFloat m_open{0};
};

class TempoButton final : public IconButton {
 public:
  TempoButton(bool fast, float buttonHeight)
      : IconButton(fast ? mat::Bolt : mat::Bedtime, 20, buttonHeight, [this] { toggle(); }),
        m_fast(fast) {
    setNoShrink();
    setPlain();
    width = 44;
    m_menu = std::make_shared<TempoChevron>([this] { menu(); });
    m_menu->setNoShrink();
    m_menu->a11y.name = fast ? Tr(L"Fast modes") : Tr(L"Slow modes");
    m_menu->tooltip = fast ? Tr(L"Choose Rush or Nightcore") : Tr(L"Choose Mellow or Slowed");
    add(m_menu);
    sync();
  }
  void arrange(Rect r) override {
    m_bounds = r;
    m_menu->arrange(Rect{.x = r.w - 14, .y = 0, .w = 14, .h = r.h});
  }
  void paint(Painter& p) override {
    IconButton::paint(p);
    paintChildren(p);
  }
  Rect tooltipAnchor() const override {
    Rect anchor = Widget::tooltipAnchor();
    anchor.w = std::max(0.0f, anchor.w - 14);
    return anchor;
  }
  void sync() {
    size_t const family = m_fast ? 1 : 0;
    int const first = m_fast ? 2 : 0;
    for (int i = first; i < first + 2; ++i)
      if (Matches(i)) Choices()[family] = i;
    int const selected = Choices()[family];
    bool const active = Matches(selected);
    bool const initial = m_selected < 0;
    m_selected = selected;
    float const fill = active ? 1.0f : 0.0f;
    float const stage = active && selected == (m_fast ? 3 : 0) ? 1.0f : 0.0f;
    if (initial) {
      m_fill.set(fill);
      m_stage.set(stage);
    } else {
      if (m_fill.target() != fill) m_fill.animateTo(fill, 320);
      if (m_stage.target() != stage) m_stage.animateTo(stage, 320);
    }
    setActive(active);
    std::wstring const name = TrP(kTempoNames[selected]);
    a11y.name = name;
    auto hint = m_fast ? Fmt(L"{}: Click to speed up, arrow for options.", name)
                       : Fmt(L"{}: Click to slow, arrow for options.", name);
    if (active) hint = Fmt(L"{}: Click to switch off, arrow for options.", name);
    tooltip = hint;
  }

 protected:
  void paintGlyph(Painter& p, Rect r, Color ink) override {
    r.w -= 14;
    float const fill = m_fill.value(), stage = m_stage.value();
    auto* factory = H()->gfx().d2d();
    ComPtr<ID2D1PathGeometry> shape;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(&shape)) || FAILED(shape->Open(&sink))) return;
    if (!m_fast) {
      ComPtr<ID2D1EllipseGeometry> outer, cutout;
      float const offset = 5.0f - 2.0f * stage;
      if (FAILED(
              factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(12, 12), 8, 8), &outer)) ||
          FAILED(factory->CreateEllipseGeometry(
              D2D1::Ellipse(D2D1::Point2F(12 + offset, 12 - offset), 8, 8), &cutout)))
        return;
      if (FAILED(outer->CombineWithGeometry(cutout.Get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr,
                                            sink.Get())))
        return;
    } else {
      // One crisp bolt expands into a shooting-star accent for Nightcore.
      std::array<D2D1_POINT_2F, 6> const points{{{.x = 14, .y = 2},
                                                 {.x = 5, .y = 13},
                                                 {.x = 11, .y = 13},
                                                 {.x = 9, .y = 22},
                                                 {.x = 19, .y = 10},
                                                 {.x = 13, .y = 10}}};
      sink->BeginFigure(points[0], D2D1_FIGURE_BEGIN_FILLED);
      sink->AddLines(points.data() + 1, 5);
      sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    }
    if (FAILED(sink->Close())) return;
    p.save();
    p.translate((r.w - 20) / 2, (r.h - 20) / 2);
    p.scale(20.0f / 24, 20.0f / 24, 0, 0);
    if (fill > 0) p.fillGeometry(shape.Get(), WithAlpha(ink, ink.a * fill));
    p.strokeGeometry(shape.Get(), nullptr, 1, 0, 0, 1.5f, ink);
    if (m_fast && stage > 0) {
      p.save();
      p.scale(stage, stage, 20, 5);
      p.fillPolygon({{.x = 20, .y = 0},
                     {.x = 21.3f, .y = 3.7f},
                     {.x = 25, .y = 5},
                     {.x = 21.3f, .y = 6.3f},
                     {.x = 20, .y = 10},
                     {.x = 18.7f, .y = 6.3f},
                     {.x = 15, .y = 5},
                     {.x = 18.7f, .y = 3.7f}},
                    WithAlpha(ink, ink.a * stage));
      p.restore();
    }
    p.restore();
  }

 private:
  void toggle() {
    int const selected = Choices()[m_fast ? 1 : 0];
    ApplyTempoPreset(Matches(selected) ? -1 : selected);
    sync();
  }
  void menu() {
    std::vector<MenuItem> items;
    MenuItem normal;
    normal.label = Tr(L"Normal");
    normal.onClick = [] { ApplyTempoPreset(-1); };
    normal.checked = IsTempo(Ctl().audio.speed(), Ctl().audio.pitch(), 1, 1);
    items.push_back(std::move(normal));
    std::array<int, 2> const order = m_fast ? std::array{2, 3} : std::array{1, 0};
    for (int const i : order) {
      MenuItem item;
      item.label = TrP(kTempoNames[i]);
      item.checked = Matches(i);
      bool const fast = m_fast;
      item.onClick = [fast, i] {
        Choices()[fast ? 1 : 0] = i;
        ApplyTempoPreset(i);
      };
      items.push_back(std::move(item));
    }
    m_menu->setOpen(true);
    std::weak_ptr<TempoChevron> const weak = m_menu;
    MenuOptions options;
    options.compact = true;
    options.mirrored = !m_fast;
    options.alignRight = !m_fast;
    options.onClose = [weak] {
      if (auto const arrow = weak.lock()) arrow->setOpen(false);
    };
    ShowMenu(items, toWindow(Point{.x = m_fast ? 0.0f : 30.0f, .y = -124}), std::move(options));
  }
  bool m_fast;
  std::shared_ptr<TempoChevron> m_menu;
  int m_selected = -1;
  AnimatedFloat m_fill{0}, m_stage{0};
};
}  // namespace

std::shared_ptr<IconButton> MakeTempoButton(bool fast, float height) {
  return std::make_shared<TempoButton>(fast, height);
}
void SyncTempoButton(IconButton& button) {
  if (auto* tempo = dynamic_cast<TempoButton*>(&button)) tempo->sync();
}
}  // namespace cr
