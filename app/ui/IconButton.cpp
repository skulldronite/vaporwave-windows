// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AccentRoles.h"
#include "ui/Controls.h"
#include "ui/TextInput.h"

#include <algorithm>
#include <cwchar>

namespace cr {

// IconButton
IconButton::IconButton(std::wstring glyph, float iconSize, float box, std::function<void()> click,
                       bool filled, const wchar_t* family)
    : onClick(std::move(click)),
      m_glyph(std::move(glyph)),
      m_family(family),
      m_icon(iconSize),
      m_box(box),
      m_filled(filled) {
  focusable = true;
  width = box;
  height = box;
  a11y.role = Role::Button;
}
void IconButton::setEnabled(bool on) {
  if (a11y.enabled == on) return;
  a11y.enabled = on;
  if (!on) {
    if (m_down && H() != nullptr) H()->capture(nullptr);
    m_down = false;
    m_kbFocus = false;
    m_hover.set(0);
    m_press.set(0);
    m_scale.set(1);
    m_fx.set(1);
    m_spin.set(m_spinTarget);
    if (H() != nullptr && H()->focus() == this) H()->setFocus(nullptr);
  }
  invalidate();
}
void IconButton::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect const r = localBounds();
  const float hv = m_hover.value(), pr = m_press.value();
  float const rad = r.w / 2;
  // a cover colour is split into a fill (dark enough for the white icon) and an ink (light enough
  // to show on the surface); colourless covers use the current theme accent
  bool const tinted = m_hasRoleTint || m_tint.r >= 0;
  AccentRoles const roles = m_hasRoleTint ? m_roleTint
                            : tinted      ? AccentRolesFor(m_tint)
                                          : AccentRoles{};
  Color const pc = tinted ? roles.fill : pal.primary;
  Color const onPc = tinted ? roles.onFill : pal.onPrimary;
  Color chipInk = pal.text;
  if (m_plain) {
    // Tempo controls stay unframed on hover as well as at rest.
  } else if (m_chip) {
    Color const base = tinted ? roles.fill : pal.primary;
    Color const white{.r = 1, .g = 1, .b = 1, .a = 1}, black{.r = 0, .g = 0, .b = 0, .a = 1};
    Color const container = m_active ? Mix(pal.surface, base, pal.dark ? 0.42f : 0.24f) : pal.high;
    chipInk = pal.textDim;
    if (m_active) {
      chipInk = pal.dark ? Mix(base, white, 0.80f) : Mix(base, black, 0.55f);
      for (int i = 0; i < 12 && ContrastRatio(chipInk, container) < 4.5f; ++i)
        chipInk = Mix(chipInk, pal.dark ? white : black, 0.2f);
    }
    Rect const disc{.x = 3, .y = 3, .w = r.w - 6, .h = r.h - 6};
    p.fillRound(disc, disc.w / 2, container);
    p.fillRound(disc, disc.w / 2, WithAlpha(pal.dark ? white : black, 0.08f * hv + 0.08f * pr));
  } else if (m_filled) {
    p.fillRound(r, rad, pc);
    p.fillRound(r, rad, WithAlpha(onPc, 0.10f * hv + 0.14f * pr));
  } else {
    Color const tint =
        pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1};
    if (m_activeCircle) {
      float const active = m_animateActive ? m_activeAmount.value() : (m_active ? 1.0f : 0);
      p.fillRound(r, rad, WithAlpha(pc, active * (tinted ? 0.65f : pal.primarySoft.a)));
    }
    p.fillRound(r, rad, WithAlpha(tint, 0.08f * hv + 0.08f * pr *
        (m_stablePress ? 1 - m_activeAmount.value() : 1)));
  }
  if (m_kbFocus)
    p.strokeRound(Rect{.x = -3, .y = -3, .w = r.w + 6, .h = r.h + 6}, rad + 3, 2, pal.primary);
  Color fg = m_active ? (tinted ? roles.ink : pc) : pal.text;
  if (m_animateActive) {
    fg = Mix(pal.text, tinted ? roles.ink : pc, m_activeAmount.value());
    if (m_activeAmount.moving()) invalidate();
  }
  if (m_filled) fg = onPc;
  if (m_chip) fg = chipInk;
  if (!a11y.enabled) fg = WithAlpha(fg, 0.4f);
  // the icon's own motion: press shrink + spring back, and the one-shot effects
  float sc = m_scale.value() * m_presence, sx = 1, rot = 0;
  float const u = m_fx.value();
  if (u < 1.0f) {
    if (m_fxKind ==
        static_cast<int>(Fx::Bump)) {  // grow to 125% in 120 ms, then a bouncy spring back to 100%
      const float split = 120.0f / 520.0f;
      sc *= u < split ? 1.0f + 0.25f * EaseFastOutSlowIn(u / split)
                      : 1.0f + 0.25f * (1.0f - EaseSpring((u - split) / (1 - split)));
    } else if (m_fxKind == static_cast<int>(Fx::Flip)) {  // a full turn about the vertical axis
      sx = std::cos(6.2831853f * EaseFastOutSlowIn(u));
    } else {  // the heart: starts small and tilted, springs to size and upright
      sc *= 1.0f - 0.5f * (1.0f - EaseSpring(std::min(1.0f, u * 1100.0f / 500.0f)));
      rot = -20.0f * (1.0f - EaseSpring(u));
    }
  }
  p.save();
  // drawn shapes (the heart, the transport and morphing icons) keep their direction when the window
  // is mirrored; font glyphs are already turned back by drawText
  if (p.mirrored() && (m_heartOn || m_transport != 0 || m_morphOn))
    p.scale(-1, 1, r.w / 2, r.h / 2);
  if (sc != 1.0f || sx != 1.0f) p.scale(sc * sx, sc, r.w / 2, r.h / 2);
  if (rot != 0.0f) p.rotate(rot, r.w / 2, r.h / 2);
  if (m_spinDir != 0) p.rotate(m_spin.value(), r.w / 2, r.h / 2);
  Color const ink = WithAlpha(fg, fg.a * (1.0f - (m_stablePress ? 0.0f : 0.25f) * pr) * m_presence);
  if (m_heartOn) {
    paintHeart(p, r, ink);
  } else if (m_transport != 0) {
    paintTransport(p, r, ink);
  } else if (m_morphOn) {
    paintMorph(p, r, ink);
  } else {
    paintGlyph(p, r, ink);
  }
  p.restore();
  if (!m_badge.empty()) {
    TextStyle b;
    b.size = 9.5f;
    b.weight = 800;
    b.trim = false;
    b.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    auto const bl = p.text().layout(m_badge, b, r.w, 16);
    DWRITE_TEXT_METRICS bm{};
    bl->GetMetrics(&bm);
    p.drawText(bl.Get(), Point{.x = 0, .y = (r.h - bm.height) / 2}, fg);
  }
}
void IconButton::paintGlyph(Painter& painter, Rect rect, Color ink) {
  TextStyle style;
  style.family = m_family;
  if (wcscmp(m_family, L"Segoe Fluent Icons") == 0 &&
      !H()->text().hasSystemFont(L"Segoe Fluent Icons"))
    style.family = L"Segoe MDL2 Assets";
  style.size = m_icon;
  style.trim = false;
  style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  auto const layout = painter.text().layout(m_glyph, style, rect.w, rect.h);
  DWRITE_TEXT_METRICS metrics{};
  layout->GetMetrics(&metrics);
  painter.drawText(layout.Get(), Point{.x = 0, .y = (rect.h - metrics.height) / 2}, ink,
                   m_followsWindow);
}
bool IconButton::pointer(const PointerEvent& e) {
  if (!a11y.enabled) return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  if (e.button == 1 && e.type == PointerEvent::Down) {
    m_down = true;
    m_press.animateTo(1, 70);
    // the filled play button is pressed all the time: it only darkens, it does not shrink
    if (!m_filled && !m_noShrink) m_scale.animateTo(m_icon >= 24 ? 0.82f : 0.93f, 90);
    H()->capture(this);
    H()->setFocus(this);
    invalidate();
    return true;
  }
  if (e.button == 1 && e.type == PointerEvent::Up && m_down) {
    m_down = false;
    m_press.animateTo(0, 160);
    m_scale.animateTo(1, 450, EaseSpring);
    H()->capture(nullptr);
    invalidate();
    if (localBounds().contains(e.pos)) fire();
    return true;
  }
  return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
}
void IconButton::play(Fx fx) {
  m_fxKind = static_cast<int>(fx);
  m_fx.set(0);
  float duration = 1100;
  if (fx == Fx::Bump)
    duration = 520;
  else if (fx == Fx::Flip)
    duration = 400;
  m_fx.animateTo(1, duration, EaseLinear);
  invalidate();
}
void IconButton::enableMorph(bool playing) {
  m_morphOn = true;
  m_morph.set(playing ? 0.0f : 1.0f);
}  // 0 = the pause bars (playing), 1 = the play triangle
void IconButton::setPlaying(bool playing, bool animate) {
  float const target = playing ? 0.0f : 1.0f;
  if (animate && m_morph.target() == target) return;
  if (animate)
    m_morph.animateTo(playing ? 0.0f : 1.0f, 260);
  else
    m_morph.set(playing ? 0.0f : 1.0f);
  invalidate();
}
void IconButton::hover(bool on) {
  on = on && a11y.enabled;
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}
bool IconButton::key(const KeyEvent& e) {
  if (!a11y.enabled) return false;
  if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
    fire();
    return true;
  }
  return false;
}
void IconButton::focusChanged(bool f) {
  m_kbFocus = f && a11y.enabled && H()->focusVisible();
  invalidate();
}

}  // namespace cr
