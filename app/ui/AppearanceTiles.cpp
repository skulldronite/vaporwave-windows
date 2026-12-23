// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AppearanceTiles.h"

#include "util/I18n.h"

#include <algorithm>

namespace cr {

namespace {
constexpr float kMockHeight = 80;
constexpr float kMockRadius = 12;
}  // namespace

ThemeTile::ThemeTile(std::wstring label, Look look, std::function<void()> click)
    : m_label(std::move(label)), m_look(look), m_click(std::move(click)) {
  focusable = true;
  a11y.role = Role::Button;
  a11y.name = Fmt(L"{} theme", m_label);
  m_light = BuildPalette(false, ColorKind::Default, Color{});
  m_dark = BuildPalette(true, ColorKind::Default, Color{});
}

void ThemeTile::setChosen(bool chosen) {
  if (chosen == m_isChosen) return;
  m_isChosen = chosen;
  m_chosen.animateTo(chosen ? 1.0f : 0.0f, 160);
  invalidate();
}

// the app in miniature: a side bar with three entries and a card with a title, two lines of text
// and a button
void ThemeTile::PaintMock(Painter& p, Rect r, const Palette& pal) {
  p.fillRound(r, kMockRadius, pal.bg);
  float const side = r.w * 0.28f;
  Rect const bar{.x = r.x + 7, .y = r.y + 7, .w = side - 7, .h = r.h - 14};
  p.fillRound(bar, 7, pal.surface);
  for (int i = 0; i < 3; ++i) {
    Rect const entry{
        .x = bar.x + 7, .y = bar.y + 9 + 11.0f * static_cast<float>(i), .w = bar.w - 14, .h = 5};
    p.fillRound(entry, 2.5f, i == 0 ? pal.primary : WithAlpha(pal.textDim, 0.55f));
  }
  Rect const card{.x = r.x + side + 7, .y = r.y + 7, .w = r.w - side - 14, .h = r.h - 14};
  p.fillRound(card, 7, pal.container);
  p.fillRound(Rect{.x = card.x + 9, .y = card.y + 10, .w = card.w * 0.5f, .h = 6}, 3, pal.text);
  p.fillRound(Rect{.x = card.x + 9, .y = card.y + 24, .w = card.w * 0.8f, .h = 4}, 2,
              WithAlpha(pal.textDim, 0.55f));
  p.fillRound(Rect{.x = card.x + 9, .y = card.y + 33, .w = card.w * 0.6f, .h = 4}, 2,
              WithAlpha(pal.textDim, 0.4f));
  p.fillRound(Rect{.x = card.x + 9, .y = card.y + card.h - 19, .w = 36, .h = 11}, 5.5f,
              pal.primary);
}

void ThemeTile::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  float const hot = m_hover.value(), chosen = m_chosen.value();
  Rect const mock{.x = 0, .y = 0, .w = r.w, .h = kMockHeight};
  if (m_look == Look::System) {  // the light theme on the left half, the dark one on the right
    p.pushClip(Rect{.x = 0, .y = 0, .w = r.w / 2, .h = kMockHeight});
    PaintMock(p, mock, m_light);
    p.popClip();
    p.pushClip(Rect{.x = r.w / 2, .y = 0, .w = r.w / 2, .h = kMockHeight});
    PaintMock(p, mock, m_dark);
    p.popClip();
  } else {
    PaintMock(p, mock, m_look == Look::Light ? m_light : m_dark);
  }
  p.strokeRound(mock, kMockRadius, 1.0f, WithAlpha(pal.outline, 0.35f + 0.35f * hot));
  if (chosen > 0.0f) p.strokeRound(mock, kMockRadius, 2.5f, WithAlpha(pal.primary, chosen));
  if (m_kbFocus)
    p.strokeRound(Rect{.x = -3, .y = -3, .w = r.w + 6, .h = kMockHeight + 6}, kMockRadius + 3, 2,
                  pal.primary);
  TextStyle style;
  style.size = 13.5f;
  style.weight = m_isChosen ? 700 : 600;
  style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  auto const layout = p.text().layout(m_label, style, r.w);
  p.drawText(layout.Get(), Point{.x = 0, .y = kMockHeight + 8}, Mix(pal.text, pal.primary, chosen));
}

void ThemeTile::hover(bool on) {
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}

bool ThemeTile::pointer(const PointerEvent& e) {
  if (e.button != 1) return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  if (e.type == PointerEvent::Down) {
    m_down = true;
    H()->capture(this);
    H()->setFocus(this);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && m_down) {
    m_down = false;
    H()->capture(nullptr);
    invalidate();
    if (localBounds().contains(e.pos)) fire();
    return true;
  }
  return false;
}

bool ThemeTile::key(const KeyEvent& e) {
  if (e.vk != VK_SPACE && e.vk != VK_RETURN) return false;
  fire();
  return true;
}

void ThemeTile::focusChanged(bool focused) {
  m_kbFocus = focused && H()->focusVisible();
  invalidate();
}

}  // namespace cr
