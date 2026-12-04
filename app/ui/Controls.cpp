#include "ui/Controls.h"

#include "ui/TextInput.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace cr {

// ------------------------------------------------------------------------------------------------ Slider
Slider::Slider() {
    focusable = true;
    height = 24;
    a11y.role = Role::Slider;
    a11y.name = L"Slider";
}
void Slider::setEnabled(bool on) {
    if (a11y.enabled == on) return;
    a11y.enabled = on;
    if (!on) {
        if (m_drag && H() != nullptr) H()->capture(nullptr);
        m_drag = false;
        m_kbFocus = false;
        m_hover.set(0);
        if (H() != nullptr && H()->focus() == this) H()->setFocus(nullptr);
    }
    invalidate();
}
void Slider::setValue(float v) {
    if (!std::isfinite(v)) return;
    v = std::clamp(v, 0.0f, 1.0f);
    if (v == m_value) return;
    m_value = v;
    invalidate();
}
void Slider::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect const r = localBounds();
    float const hv = a11y.enabled ? m_hover.value() : 0.0f;
    float const th = 4 + 2 * hv;  // the track thickens a little on hover
    float const opacity = a11y.enabled ? 1.0f : 0.45f;
    Color const tint = fill.r < 0 ? pal.primary : fill;
    Color const f = WithAlpha(tint, tint.a * opacity);
    Color const trackColor = WithAlpha(pal.text, 0.16f * opacity);
    bool const showFocus = a11y.enabled && m_kbFocus;
    float const thumbVisibility = alwaysShowThumb ? 1.0f : std::max(hv, m_drag ? 1.0f : 0.0f);
    float const showThumb = a11y.enabled ? thumbVisibility : 0.0f;
    float const rad = 7.0f + (m_drag ? 0.5f : 0.0f);
    float const thumbAlpha = showFocus ? 1.0f : showThumb;
    Color const thumbInk = WithAlpha(pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : f, opacity * thumbAlpha);
    if (vertical) {
        const float cx = r.w / 2, y = r.h * (1 - m_value);
        p.fillRound(Rect{.x = cx - th / 2, .y = 0, .w = th, .h = r.h}, th / 2, trackColor);
        p.fillRound(Rect{.x = cx - th / 2, .y = std::min(y, r.h - th), .w = th, .h = std::max(th, r.h - y)}, th / 2, f);
        if (showThumb > 0.01f || showFocus) {
            float const ty = std::clamp(y, rad, r.h - rad);
            p.fillEllipse(Point{.x = cx, .y = ty}, rad, rad, thumbInk);
            if (showFocus)
                p.strokeRound(Rect{.x = cx - rad - 3, .y = ty - rad - 3, .w = 2 * rad + 6, .h = 2 * rad + 6}, rad + 3,
                              2, pal.primary);
        }
        return;
    }
    float const cy = r.h / 2;
    Rect const track{.x = 0, .y = cy - th / 2, .w = r.w, .h = th};
    p.fillRound(track, th / 2, trackColor);
    float const x = r.w * m_value;
    p.fillRound(Rect{.x = 0, .y = cy - th / 2, .w = std::max(th, x), .h = th}, th / 2, f);
    if (showThumb > 0.01f || showFocus) {
        p.fillEllipse(Point{.x = std::clamp(x, rad, r.w - rad), .y = cy}, rad, rad, thumbInk);
        if (showFocus)
            p.strokeRound(Rect{.x = x - rad - 3, .y = cy - rad - 3, .w = 2 * rad + 6, .h = 2 * rad + 6}, rad + 3, 2,
                          pal.primary);
    }
}
void Slider::setFromX(float x, bool final) {
    if (!a11y.enabled) return;
    float const v = std::clamp(x / std::max(1.0f, len()), 0.0f, 1.0f);
    m_value = v;
    invalidate();
    if (onChange) onChange(v, final);
}
bool Slider::pointer(const PointerEvent& e) {
    if (!a11y.enabled)
        return e.type == PointerEvent::Down || e.type == PointerEvent::Up || e.type == PointerEvent::Wheel;
    if (e.type == PointerEvent::Down && e.button == 1) {
        m_drag = true;
        H()->capture(this);
        H()->setFocus(this);
        setFromX(axis(e.pos), false);
        return true;
    }
    if (e.type == PointerEvent::Move && m_drag) {
        setFromX(axis(e.pos), false);
        return true;
    }
    if (e.type == PointerEvent::Up && e.button == 1 && m_drag) {
        m_drag = false;
        H()->capture(nullptr);
        setFromX(axis(e.pos), true);
        return true;
    }
    if (e.type == PointerEvent::Wheel) {
        setFromX(len() * std::clamp(m_value + e.wheel * step, 0.0f, 1.0f), true);
        return true;
    }
    return false;
}
void Slider::hover(bool on) {
    on = on && a11y.enabled;
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}
bool Slider::key(const KeyEvent& e) {
    if (!a11y.enabled) return false;
    if (e.vk == VK_LEFT || e.vk == VK_DOWN) {
        setFromX(len() * std::clamp(m_value - step, 0.0f, 1.0f), true);
        return true;
    }
    if (e.vk == VK_RIGHT || e.vk == VK_UP) {
        setFromX(len() * std::clamp(m_value + step, 0.0f, 1.0f), true);
        return true;
    }
    return false;
}
void Slider::focusChanged(bool f) {
    m_kbFocus = f && a11y.enabled && H()->focusVisible();
    invalidate();
}

// ------------------------------------------------------------------------------------------------ Switch
Switch::Switch(bool on) : m_on(on), m_t(on ? 1.0f : 0.0f) {
    focusable = true;
    a11y.role = Role::CheckBox;
    a11y.name = L"Switch";
}
void Switch::set(bool on, bool animate) {
    m_on = on;
    if (animate)
        m_t.animateTo(on ? 1.0f : 0.0f, 160);
    else
        m_t.set(on ? 1.0f : 0.0f);
    invalidate();
}
void Switch::toggle() {
    if (!a11y.enabled) return;
    set(!m_on);
    if (onChange) onChange(m_on);
}
void Switch::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect const r = localBounds();
    const float t = m_t.value(), hv = m_hover.value();
    Color const off = WithAlpha(pal.text, 0.22f);
    p.fillRound(r, r.h / 2, Mix(off, pal.primary, t));
    if (t < 0.99f) p.strokeRound(r, r.h / 2, 1.5f, WithAlpha(pal.outline, 0.9f * (1 - t)));
    float const rad = 7.0f + 2.0f * t + 1.0f * hv;
    float const x = r.h / 2 + (r.w - r.h) * t;
    p.fillEllipse(Point{.x = x, .y = r.h / 2}, rad, rad, Mix(pal.outline, pal.onPrimary, t));
    if (m_kbFocus) p.strokeRound(Rect{.x = -3, .y = -3, .w = r.w + 6, .h = r.h + 6}, r.h / 2 + 3, 2, pal.primary);
}
bool Switch::pointer(const PointerEvent& e) {
    if (!a11y.enabled) return false;
    if (e.type == PointerEvent::Down && e.button == 1) {
        H()->setFocus(this);
        return true;
    }
    if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
        toggle();
        return true;
    }
    return false;
}
bool Switch::key(const KeyEvent& e) {
    if (!a11y.enabled) return false;
    if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
        toggle();
        return true;
    }
    return false;
}
void Switch::focusChanged(bool f) {
    m_kbFocus = f && a11y.enabled && H()->focusVisible();
    invalidate();
}
void Switch::hover(bool on) {
    on = on && a11y.enabled;
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}

}  // namespace cr
