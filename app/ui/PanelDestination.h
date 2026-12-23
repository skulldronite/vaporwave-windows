// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "core/App.h"
#include "ui/AccentRoles.h"
#include "ui/MatIcons.h"
#include "ui/NowPlaying.h"
#include "util/I18n.h"

namespace cr {
class PanelDestination : public Button {
 public:
  explicit PanelDestination(std::function<void()> action) : Button(L"", std::move(action)) {
    height = 34;
    setBack(false);
  }
  void setBack(bool back) {
    if (m_ready && m_back == back) return;
    m_back = back;
    a11y.name = tooltip = back ? Tr(L"Back to Queue") : Tr(L"Lyrics");
    TextStyle label;
    label.size = 13;
    label.weight = 600;
    label.trim = false;
    auto const text = H()->text().layout(a11y.name, label, 300);
    DWRITE_TEXT_METRICS metrics{};
    text->GetMetrics(&metrics);
    float const target = metrics.widthIncludingTrailingWhitespace + 48;
    if (m_ready) {
      m_width.animateTo(target, 260);
      m_backBlend.animateTo(back ? 1.0f : 0.0f, 260);
    } else {
      m_width.set(target);
      m_backBlend.set(back ? 1.0f : 0.0f);
    }
    m_ready = true;
    invalidateLayout();
  }
  static float lyricsWidth() {
    TextStyle label;
    label.size = 13;
    label.weight = 600;
    label.trim = false;
    return H()->text().measure(Tr(L"Lyrics"), label).widthIncludingTrailingWhitespace + 48;
  }
  Size measure(Size) override { return {.w = m_width.value(), .h = 34}; }
  void setShown(bool shown, bool animate = true) {
    if (m_shown == shown && animate) return;
    m_shown = shown;
    if (animate)
      m_presence.animateTo(shown ? 1.0f : 0.0f, 220);
    else
      m_presence.set(shown ? 1.0f : 0.0f);
    visible = shown || m_presence.moving();
    a11y.exposed = shown;
    invalidate();
  }
  Widget* hitTest(Point point) override { return m_shown ? Button::hitTest(point) : nullptr; }
  void paint(Painter& p) override {
    float const presence = m_presence.value();
    if (presence <= 0) {
      visible = false;
      return;
    }
    p.pushClip({.w = m_bounds.w * presence, .h = m_bounds.h});
    Button::paint(p);
    AccentRoles roles{};
    bool moving = false;
    Color ink = Pal().text;
    if (Ctl().user.settings.artColors && !Pal().highContrast && PlayerArtRoles(roles, moving))
      ink = roles.ink;
    float const blend = m_backBlend.value();
    auto const draw = [&](bool back, float alpha) {
      if (alpha <= 0) return;
      Color const color = WithAlpha(ink, ink.a * alpha);
      TextStyle label;
      label.size = 13;
      label.weight = 600;
      label.trim = false;
      auto const text = p.text().layout(back ? Tr(L"Back to Queue") : Tr(L"Lyrics"), label, 300);
      DWRITE_TEXT_METRICS metrics{};
      text->GetMetrics(&metrics);
      float const x = 12;
      float const cy = m_bounds.h / 2;
      if (back) {
        p.fillRound({.x = x + 1, .y = cy - 0.8f, .w = 14, .h = 1.6f}, 0.8f, color);
        p.fillPolygon({{.x = x, .y = cy}, {.x = x + 6, .y = cy - 5}, {.x = x + 6, .y = cy + 5}},
                      color);
      } else {
        TextStyle icon;
        icon.family = L"Vaporwave Icons";
        icon.size = 18;
        icon.trim = false;
        auto const glyph = p.text().layout(mat::Lyrics, icon, 20);
        DWRITE_TEXT_METRICS gm{};
        glyph->GetMetrics(&gm);
        p.drawText(glyph.Get(), {.x = x, .y = (m_bounds.h - gm.height) / 2}, color);
      }
      p.drawText(text.Get(), {.x = x + 24, .y = (m_bounds.h - metrics.height) / 2}, color);
    };
    draw(false, 1 - blend);
    draw(true, blend);
    p.popClip();
    if (m_width.moving()) invalidateLayout();
    if (moving || m_presence.moving() || m_backBlend.moving()) invalidate();
  }

 private:
  bool m_back = false, m_shown = false, m_ready = false;
  AnimatedFloat m_presence{0}, m_width{96}, m_backBlend{0};
};
}  // namespace cr
