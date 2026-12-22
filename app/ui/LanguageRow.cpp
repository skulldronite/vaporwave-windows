// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/LanguageRow.h"
#include "ui/AccentRoles.h"
#include "ui/Icons.h"
#include "util/Text.h"

#include <algorithm>
#include <cwchar>

namespace cr {
namespace {
constexpr float kRadius = 14;
constexpr float kTrailing = 44;  // room for the tick or the arrow
}  // namespace

LanguageRow::LanguageRow(const vw::Language& language, Look look, std::function<void()> click)
    : m_language(&language), m_look(look), m_click(std::move(click)) {
  focusable = true;
  a11y.role = Role::Button;
  setLanguage(language);
}

void LanguageRow::setLanguage(const vw::Language& language) {
  m_language = &language;
  a11y.name = std::wstring(language.nativeName) + L", " + vw::Widen(language.englishName);
  invalidate();
}

void LanguageRow::setChosen(bool chosen) {
  if (chosen == m_isChosen) return;
  m_isChosen = chosen;
  m_chosen.animateTo(chosen ? 1.0f : 0.0f, 160);
  invalidate();
}

Size LanguageRow::measure(Size avail) {
  return Size{.w = avail.w, .h = m_look == Look::Tile ? 60.0f : 54.0f};
}

void LanguageRow::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  float const hot = m_hover.value(), pressed = m_press.value(), chosen = m_chosen.value();
  Color const tint =
      pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1};
  Color const base = Mix(pal.high, tint, 0.07f + 0.06f * hot + 0.07f * pressed);
  Color const surface = Mix(base, pal.primarySoft, pal.primarySoft.a);
  Color const ink = pal.highContrast ? pal.onPrimary : ReadableAccentInk(pal.primary, surface);
  p.fillRound(r, kRadius, WithAlpha(tint, 0.07f + 0.06f * hot + 0.07f * pressed));
  if (chosen > 0.0f) {
    p.fillRound(r, kRadius, WithAlpha(pal.primarySoft, pal.primarySoft.a * chosen));
    p.strokeRound(r, kRadius, 1.5f, WithAlpha(ink, chosen));
  }
  if (m_kbFocus)
    p.strokeRound(Rect{.x = -3, .y = -3, .w = r.w + 6, .h = r.h + 6}, kRadius + 3, 2, pal.primary);

  std::wstring const english = vw::Widen(m_language->englishName);
  bool const same = english == m_language->nativeName;
  TextStyle name;
  name.size = m_look == Look::Tile ? 16.0f : 15.0f;
  name.weight = m_isChosen ? 700 : 600;
  auto const nameLayout = p.text().layout(m_language->nativeName, name, r.w - 36 - kTrailing);
  DWRITE_TEXT_METRICS nm{};
  nameLayout->GetMetrics(&nm);
  TextStyle dim;
  dim.size = 12;
  dim.weight = 400;
  auto const dimLayout = p.text().layout(english, dim, r.w - 36 - kTrailing);
  DWRITE_TEXT_METRICS sm{};
  dimLayout->GetMetrics(&sm);
  float const block = nm.height + (same ? 0.0f : sm.height + 1);
  float const top = (r.h - block) / 2;
  p.drawText(nameLayout.Get(), Point{.x = 18, .y = top}, Mix(pal.text, ink, chosen));
  if (!same) p.drawText(dimLayout.Get(), Point{.x = 18, .y = top + nm.height + 1}, pal.textDim);

  bool const tick = m_look == Look::Entry;
  if (tick && chosen <= 0.0f) return;
  TextStyle icon;
  icon.family = p.text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                : L"Segoe MDL2 Assets";
  icon.size = tick ? 18.0f : 14.0f;
  icon.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  icon.trim = false;
  auto const glyph = p.text().layout(tick ? icon::Check : icon::ChevronRight, icon, kTrailing);
  DWRITE_TEXT_METRICS gm{};
  glyph->GetMetrics(&gm);
  p.drawText(glyph.Get(), Point{.x = r.w - kTrailing - 6, .y = (r.h - gm.height) / 2},
             tick ? WithAlpha(ink, chosen) : pal.textDim, !tick);
}

void LanguageRow::hover(bool on) {
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}

bool LanguageRow::pointer(const PointerEvent& e) {
  if (e.button != 1) return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  if (e.type == PointerEvent::Down) {
    m_down = true;
    m_press.animateTo(1, 80);
    H()->capture(this);
    H()->setFocus(this);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && m_down) {
    m_down = false;
    m_press.animateTo(0, 160);
    H()->capture(nullptr);
    invalidate();
    if (localBounds().contains(e.pos)) fire();
    return true;
  }
  return false;
}

bool LanguageRow::key(const KeyEvent& e) {
  if (e.vk != VK_SPACE && e.vk != VK_RETURN) return false;
  fire();
  return true;
}

void LanguageRow::focusChanged(bool focused) {
  m_kbFocus = focused && H()->focusVisible();
  invalidate();
}

}  // namespace cr
