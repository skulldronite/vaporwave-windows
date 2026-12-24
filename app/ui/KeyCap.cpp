// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/KeyCap.h"

#include <algorithm>
#include <cmath>

namespace cr {

namespace {
constexpr float kHeight = 30.0f;
constexpr float kLip = 2.5f;  // the edge showing under the cap
constexpr float kRadius = 8.0f;
constexpr float kBadge = 8.0f;  // radius of the remove badge; half of it sticks out of the cap
constexpr float kPadding = 11.0f;

TextStyle CapStyle() {
  TextStyle s;
  s.size = 12.5f;
  s.weight = 650;
  s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  return s;
}
}  // namespace

KeyCap::KeyCap(std::wstring label) : m_label(std::move(label)) {
  a11y.role = Role::Text;
  a11y.name = m_label;
}

void KeyCap::setLabel(std::wstring label) {
  m_label = std::move(label);
  a11y.name = m_label;
  invalidateLayout();
}

void KeyCap::activate(std::function<void()> click, std::function<void()> remove) {
  m_click = std::move(click);
  m_remove = std::move(remove);
  focusable = true;
  a11y.role = Role::Button;
  invalidateLayout();
}

Size KeyCap::measure(Size) {
  auto const metrics = H()->text().measure(m_label, CapStyle());
  float const text = std::ceil(metrics.widthIncludingTrailingWhitespace);
  float const reserve = m_remove || reserveBadge ? kBadge : 0.0f;
  return Size{.w = std::max(32.0f, text + 2 * kPadding) + reserve, .h = kHeight + kLip + reserve};
}

Rect KeyCap::capRect() const {
  float const reserve = m_remove || reserveBadge ? kBadge : 0.0f;
  return Rect{.x = 0, .y = reserve, .w = m_bounds.w - reserve, .h = kHeight};
}

Rect KeyCap::badgeRect() const {
  Rect const cap = capRect();
  return Rect{.x = cap.x + cap.w - kBadge, .y = cap.y - kBadge, .w = 2 * kBadge, .h = 2 * kBadge};
}

void KeyCap::paint(Painter& p) {
  const Palette& pal = Pal();
  Rect cap = capRect();
  float const hot = m_hover.value();
  Color const white{.r = 1, .g = 1, .b = 1, .a = 1}, black{.r = 0, .g = 0, .b = 0, .a = 1};
  if (m_selected) {
    p.fillRound(cap, kRadius, pal.primary);
  } else if (dashed) {
    if (m_dash == nullptr) {
      ComPtr<ID2D1Factory> factory;
      p.dc()->GetFactory(&factory);
      ComPtr<ID2D1Factory1> factory1;
      factory.As(&factory1);
      if (factory1 != nullptr)
        factory1->CreateStrokeStyle(
            D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
                                        D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_ROUND, 10.0f,
                                        D2D1_DASH_STYLE_DASH, 0.0f),
            nullptr, 0, &m_dash);
    }
    p.fillRound(cap, kRadius, WithAlpha(pal.dark ? white : black, 0.03f + 0.06f * hot));
    p.strokeRound(cap, kRadius, 1.5f, WithAlpha(pal.textDim, 0.55f + 0.35f * hot), m_dash.Get());
  } else {
    Color const face = Mix(pal.highest, pal.dark ? white : black, 0.05f + 0.07f * hot);
    Color const lip = Mix(pal.highest, black, pal.dark ? 0.5f : 0.22f);
    p.fillRound(Rect{.x = cap.x, .y = cap.y + kLip, .w = cap.w, .h = cap.h}, kRadius, lip);
    if (m_down == 1) cap.y += 1.5f;  // pressed: the cap sinks onto its lip
    p.fillRound(cap, kRadius, face);
    p.strokeRound(cap, kRadius, 1.0f, WithAlpha(pal.outline, 0.35f));
  }
  if (m_kbFocus)
    p.strokeRound(Rect{.x = cap.x - 3, .y = cap.y - 3, .w = cap.w + 6, .h = cap.h + kLip + 6},
                  kRadius + 3, 2, pal.primary);
  auto const layout = p.text().layout(m_label, CapStyle(), cap.w);
  DWRITE_TEXT_METRICS tm{};
  layout->GetMetrics(&tm);
  Color ink = dashed ? pal.textDim : pal.text;
  if (m_selected) ink = pal.onPrimary;
  p.drawText(layout.Get(), Point{.x = cap.x, .y = cap.y + (cap.h - tm.height) / 2}, ink);
  float const badge = m_remove ? m_badge.value() : 0.0f;
  if (badge > 0.0f) {  // the remove badge pops in on the corner
    Rect const b = badgeRect();
    Point const centre{.x = b.x + b.w / 2, .y = b.y + b.h / 2};
    Color const fill = m_overBadge ? pal.primary : pal.text;
    Color const glyph = m_overBadge ? pal.onPrimary : pal.surface;
    p.fillEllipse(centre, (kBadge - 1) * badge, (kBadge - 1) * badge, fill);
    TextStyle gs;
    gs.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                 : L"Segoe MDL2 Assets";
    gs.size = 8.0f;
    gs.trim = false;
    gs.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    auto const gl = p.text().layout(L"\xE711", gs, b.w, b.h);
    DWRITE_TEXT_METRICS gm{};
    gl->GetMetrics(&gm);
    p.drawText(gl.Get(), Point{.x = b.x, .y = centre.y - gm.height / 2}, WithAlpha(glyph, badge));
  }
}

void KeyCap::setSelected(bool selected) {
  m_selected = selected;
  invalidate();
}

void KeyCap::showBadge(bool shown) {
  if (m_remove) m_badge.animateTo(shown ? 1.0f : 0.0f, 120);
}

void KeyCap::hover(bool on) {
  if (!m_click) return;
  m_over = on;
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  showBadge(on || m_kbFocus);
  if (!on) m_overBadge = false;
  H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  invalidate();
}

bool KeyCap::pointer(const PointerEvent& e) {
  if (!m_click) return false;
  using enum PointerEvent::Type;
  if (e.type == Move || e.type == Leave) {
    bool const over = e.type == Move && badgeShown() && badgeRect().contains(e.pos);
    if (over != m_overBadge) {
      m_overBadge = over;
      invalidate();
    }
    return true;
  }
  if (e.button != 1) return e.type == Down || e.type == Up;
  if (e.type == Down) {
    m_down = badgeShown() && badgeRect().contains(e.pos) ? 2 : 1;
    H()->capture(this);
    H()->setFocus(this);
    invalidate();
    return true;
  }
  if (e.type == Up && m_down != 0) {
    int const pressed = m_down;
    m_down = 0;
    H()->capture(nullptr);
    invalidate();
    bool const onBadge = badgeShown() && badgeRect().contains(e.pos);
    if (pressed == 2 && onBadge)
      m_remove();
    else if (pressed == 1 && !onBadge && localBounds().contains(e.pos))
      m_click();
    return true;
  }
  return false;
}

bool KeyCap::key(const KeyEvent& e) {
  if (!m_click) return false;
  if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
    m_click();
    return true;
  }
  if (m_remove && (e.vk == VK_DELETE || e.vk == VK_BACK)) {
    m_remove();
    return true;
  }
  return false;
}

void KeyCap::focusChanged(bool focused) {
  m_kbFocus = focused && H()->focusVisible();
  showBadge(m_kbFocus || m_over);
  invalidate();
}

}  // namespace cr
