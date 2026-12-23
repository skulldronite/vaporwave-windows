// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/FxExpansion.h"

#include "core/App.h"
#include "ui/VisualizerTuning.h"
#include "util/I18n.h"

#include <algorithm>

namespace cr {
namespace {
class ExpandButton final : public IconButton {
 public:
  explicit ExpandButton(std::function<void()> toggle) : IconButton(L"", 16, 28, std::move(toggle)) {
    setPlain();
    setNoShrink();
  }
  void paint(Painter& painter) override {
    bool const expanded = Ctl().user.settings.fxVisualizerExpanded;
    a11y.name = expanded ? Tr(L"Restore FX Studio") : Tr(L"Expand visualizer");
    tooltip = a11y.name;
    setPresence(0.5f + 0.5f * m_hot.value());
    IconButton::paint(painter);
  }
  void hover(bool on) override {
    m_hot.animateTo(on ? 1.0f : 0.0f, 160);
    IconButton::hover(on);
  }

 protected:
  void paintGlyph(Painter& painter, Rect rect, Color ink) override {
    bool const inward = Ctl().user.settings.fxVisualizerExpanded;
    painter.save();
    painter.translate(rect.w / 2, rect.h / 2);
    ComPtr<ID2D1SolidColorBrush> brush;
    if (FAILED(painter.dc()->CreateSolidColorBrush(D2D1::ColorF(ink.r, ink.g, ink.b, ink.a),
                                                   &brush))) {
      painter.restore();
      return;
    }
    auto const line = [&](Point a, Point b) {
      painter.dc()->DrawLine(D2D1::Point2F(a.x, a.y), D2D1::Point2F(b.x, b.y), brush.Get(), 1.5f);
    };
    for (int const sign : {-1, 1}) {
      auto const s = static_cast<float>(sign);
      Point const tip{.x = (inward ? 1.5f : 6.5f) * s, .y = (inward ? -1.5f : -6.5f) * s};
      Point const tail{.x = (inward ? 6.5f : 1.5f) * s, .y = (inward ? -6.5f : -1.5f) * s};
      line(tail, tip);
      float const d = (inward ? 1.0f : -1.0f) * 4.0f * s;
      line(tip, Point{.x = tip.x + d, .y = tip.y});
      line(tip, Point{.x = tip.x, .y = tip.y - d});
    }
    painter.restore();
  }

 private:
  AnimatedFloat m_hot{0};
};

class VisualizerCard final : public Panel {
 public:
  VisualizerCard(std::shared_ptr<Spectrum> spectrum, std::function<void()> toggle)
      : Panel(true),
        m_spectrum(std::move(spectrum)),
        m_expand(std::make_shared<ExpandButton>(std::move(toggle))) {
    m_expand->a11y.name = Ctl().user.settings.fxVisualizerExpanded ? Tr(L"Restore FX Studio")
                                                                   : Tr(L"Expand visualizer");
    add(m_spectrum);
    m_preview = std::make_shared<IconButton>(
        L"\xE9E9", 16.0f, 28.0f,
        [this] {
          auto& open = Ctl().user.settings.fxVisualizerExpanded ? ExpandedVisualizerTuningOpen()
                                                                : PreviewVisualizerTuningOpen();
          open = !open;
          m_preview->setActive(open);
          Widget::invalidateLayout();
        },
        false, L"Segoe Fluent Icons");
    m_preview->setPlain();
    m_preview->setNoShrink();
    m_preview->setActive(PreviewVisualizerTuningOpen());
    m_preview->a11y.name = Tr(L"Toggle visualizer tuner");
    m_preview->tooltip = Tr(L"Show or hide visualizer tuner");
    add(m_preview);
    add(m_expand);
  }
  Size measure(Size avail) override {
    auto const spectrum = m_spectrum->desired(Size{.w = avail.w, .h = avail.h});
    return Size{.w = avail.w, .h = spectrum.h + padding.t + padding.b};
  }
  void arrange(Rect rect) override {
    m_bounds = rect;
    m_spectrum->arrange(Rect{.x = padding.l,
                             .y = padding.t,
                             .w = std::max(1.0f, rect.w - padding.l - padding.r),
                             .h = std::max(1.0f, rect.h - padding.t - padding.b)});
    m_expand->arrange(Rect{.x = std::max(0.0f, rect.w - 38), .y = 8, .w = 28, .h = 28});
    bool const expanded = Ctl().user.settings.fxVisualizerExpanded;
    m_preview->setActive(expanded ? ExpandedVisualizerTuningOpen() : PreviewVisualizerTuningOpen());
    m_preview->a11y.name =
        expanded ? Tr(L"Toggle expanded tuning") : Tr(L"Toggle visualizer tuner");
    m_preview->tooltip =
        expanded ? Tr(L"Show or hide expanded tuning") : Tr(L"Show or hide visualizer tuner");
    m_preview->visible = Ctl().user.settings.visualizer.enabled;
    m_preview->arrange(Rect{.x = std::max(0.0f, rect.w - 72), .y = 8, .w = 28, .h = 28});
  }

 private:
  std::shared_ptr<Spectrum> m_spectrum;
  std::shared_ptr<ExpandButton> m_expand;
  std::shared_ptr<IconButton> m_preview;
};
}  // namespace

std::shared_ptr<Panel> MakeVisualizerCard(std::shared_ptr<Spectrum> spectrum,
                                          std::function<void()> toggle) {
  return std::make_shared<VisualizerCard>(std::move(spectrum), std::move(toggle));
}

FxExpansion::FxExpansion(Panel& card) : m_card(card) {
  m_t.set(Ctl().user.settings.fxVisualizerExpanded ? 1.0f : 0.0f);
}
void FxExpansion::toggle() {
  auto& expanded = Ctl().user.settings.fxVisualizerExpanded;
  expanded = !expanded;
  Ctl().user.markDirty();
  m_t.animateTo(expanded ? 1.0f : 0.0f, 360);
  Widget::invalidateLayout();
}
void FxExpansion::prepare(const ColumnPage& page) {
  for (auto const& section : page.fold->children())
    section->visible = true;
}
void FxExpansion::arrange(ColumnPage& page, Rect bounds) {
  Point const origin = page.toWindow({});
  Point const start = m_card.toWindow({});
  Point const parent = m_card.parent()->toWindow({});
  Rect const normal{.x = start.x - origin.x,
                    .y = start.y - origin.y,
                    .w = m_card.bounds().w,
                    .h = m_card.bounds().h};
  Rect const full{
      .x = 12, .y = 12, .w = std::max(1.0f, bounds.w - 24), .h = std::max(1.0f, bounds.h - 24)};
  float const t = m_t.value();
  SetVisualizerExpansion(t);
  auto const mix = [t](float a, float b) { return a + (b - a) * t; };
  m_frame = Rect{.x = mix(normal.x, full.x),
                 .y = mix(normal.y, full.y),
                 .w = mix(normal.w, full.w),
                 .h = mix(normal.h, full.h)};
  m_card.arrange(Rect{.x = m_frame.x + origin.x - parent.x,
                      .y = m_frame.y + origin.y - parent.y,
                      .w = m_frame.w,
                      .h = m_frame.h});
  for (auto const& section : page.fold->children())
    section->visible = section.get() == &m_card || t < 0.999f;
  m_arranged = t;
}
void FxExpansion::paint(const ColumnPage& page, Painter& painter) {
  float const t = m_t.value();
  SetVisualizerExpansion(t);
  painter.pushClip(page.localBounds());
  m_card.occluded = true;
  if (t < 0.999f) {
    painter.pushOpacity(1 - t, page.localBounds());
    page.paintChildren(painter);
    painter.popOpacity();
  }
  m_card.occluded = false;
  painter.save();
  painter.translate(m_frame.x, m_frame.y);
  m_card.paint(painter);
  painter.restore();
  painter.popClip();
  if (m_t.moving() || m_arranged != t) Widget::invalidateLayout();
}
Widget* FxExpansion::hitTest(Point point) {
  if (!m_frame.contains(point)) return nullptr;
  return m_card.hitTest(Point{.x = point.x - m_frame.x, .y = point.y - m_frame.y});
}

}  // namespace cr
