#include "ui/Widget.h"

#include <algorithm>
#include <random>

namespace cr {

// ------------------------------------------------------------------------------------------------ Button
Button::Button(std::wstring label, std::function<void()> click, bool filled_)
    : onClick(std::move(click)), filled(filled_), m_label(std::move(label)) {
    focusable = true;
    a11y.role = Role::Button;
    a11y.name = m_label;
    style.weight = 600;
}
void Button::setLabel(std::wstring l) {
    m_label = std::move(l);
    a11y.name = m_label;
    invalidateLayout();
}
void Button::setEnabled(bool on) {
    if (a11y.enabled == on) return;
    a11y.enabled = on;
    if (!on) {
        if (H() != nullptr) {
            if (m_down) H()->capture(nullptr);
            if (H()->focus() == this) H()->setFocus(nullptr);
            if (m_isHover) H()->setCursor(IDC_ARROW);
        }
        m_down = m_isHover = m_kbFocus = m_rolling = false;
        m_rollStep = -1;
        m_hover.set(0);
        m_press.set(0);
    }
    invalidate();
}
Size Button::measure(Size) {
    auto const m = H()->text().measure(m_label, style);
    return Size{.w = std::ceil(m.widthIncludingTrailingWhitespace) + 36 + (m_dice ? 29.0f : 0.0f), .h = 40};
}
void Button::paint(Painter& p) {
    bool const enabled = a11y.enabled;
    if (!enabled) p.pushOpacity(0.4f);
    const Palette& pal = Pal();
    Rect const r = localBounds();
    float const rad = r.h / 2;
    const float hv = enabled ? m_hover.value() : 0.0f, pr = enabled ? m_press.value() : 0.0f;
    if (filled) {
        p.fillRound(r, rad, pal.primary);
        p.fillRound(r, rad, WithAlpha(pal.onPrimary, 0.10f * hv + 0.12f * pr));
    } else {
        p.fillRound(r, rad,
                    WithAlpha(pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1},
                              0.07f + 0.07f * hv + 0.08f * pr));
    }
    if (enabled && m_kbFocus)
        p.strokeRound(Rect{.x = r.x - 3, .y = r.y - 3, .w = r.w + 6, .h = r.h + 6}, rad + 3, 2, pal.primary);
    TextStyle s = style;
    s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    auto const l = p.text().layout(m_label, s, r.w - (m_dice ? 29.0f : 0.0f));
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    Color const ink = filled ? pal.onPrimary : pal.text;
    p.drawText(l.Get(), Point{.x = m_dice ? 29.0f : 0.0f, .y = (r.h - tm.height) / 2}, ink);
    if (m_dice) {
        // a die: rounded square with up to 6 pips; while rolling it turns a full circle in six quick steps with a new
        // face each step
        double const el = m_rolling ? NowMs() - m_rollT0 : 0;
        int const step = std::min(6, static_cast<int>(el / 90.0));
        float const angle = m_rolling ? static_cast<float>(std::min(360.0, el / 90.0 * 60.0)) : 0.0f;
        float cx = 28.0f, cy = r.h / 2;
        auto const textW = std::ceil(tm.widthIncludingTrailingWhitespace);
        cx = (r.w - (textW + 29.0f)) / 2 + 10;
        p.save();
        p.rotate(angle, cx, cy);
        // a solid die with the pips cut out of it (they show the button colour)
        Color const hole = filled ? pal.primary : Mix(pal.high, pal.highest, 0.0f);
        p.fillRound(Rect{.x = cx - 10, .y = cy - 10, .w = 20, .h = 20}, 5.5f, ink);
        static const int pat[7][6] = {
            {-1}, {4, -1}, {0, 8, -1}, {0, 4, 8, -1}, {0, 2, 6, 8, -1}, {0, 2, 4, 6, 8, -1}, {0, 2, 3, 5, 6, 8}};
        for (int k = 0; k < 6 && pat[m_dieValue][k] >= 0; ++k) {
            int const i = pat[m_dieValue][k];
            p.fillEllipse(Point{.x = cx - 10 + 4.4f + 5.6f * static_cast<float>(i % 3),
                                .y = cy - 10 + 4.4f + 5.6f * std::floor(static_cast<float>(i) / 3.0f)},
                          1.9f, 1.9f, hole);
        }
        p.restore();
        if (m_rolling) {
            if (step != m_rollStep) {
                m_rollStep = step;
                if (step < 6) {
                    static thread_local std::mt19937 rng{std::random_device{}()};
                    std::uniform_int_distribution<int> otherFace(1, 5);
                    const int v = otherFace(rng);
                    m_dieValue = v >= m_dieValue ? v + 1 : v;
                }
            }
            if (step >= 6) {
                m_rolling = false;
                m_rollStep = -1;
                auto const fn = onClick;
                H()->defer([fn] {
                    if (fn) fn();
                });
            } else
                invalidate();
        }
    }
    if (!enabled) p.popOpacity();
}
void Button::hover(bool on) {
    on = on && a11y.enabled;
    m_isHover = on;
    m_hover.animateTo(on ? 1.0f : 0.0f, 120);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}
bool Button::pointer(const PointerEvent& e) {
    if (!a11y.enabled) return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
    if (e.button == 1 && e.type == PointerEvent::Down) {
        m_down = true;
        m_press.animateTo(1, 80);
        H()->capture(this);
        H()->setFocus(this);
        invalidate();
        return true;
    }
    if (e.type == PointerEvent::Up && e.button == 1 && m_down) {
        m_down = false;
        m_press.animateTo(0, 160);
        H()->capture(nullptr);
        invalidate();
        if (localBounds().contains(e.pos)) fire();
        return true;
    }
    return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
}
bool Button::key(const KeyEvent& e) {
    if (!a11y.enabled) return false;
    if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
        m_kbFocus = true;
        m_press.animateTo(1, 60);
        fire();
        m_press.animateTo(0, 200);
        invalidate();
        return true;
    }
    return false;
}
void Button::focusChanged(bool f) {
    m_kbFocus = f && a11y.enabled && H()->focusVisible();
    invalidate();
}
void Button::fire() {
    if (!a11y.enabled || !onClick) return;
    if (m_dice) {
        if (!m_rolling) {
            m_rolling = true;
            m_rollT0 = NowMs();
            invalidate();
        }
        return;
    }
    onClick();
}

}  // namespace cr
