#include "ui/VolumeButton.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cr {
namespace {
void StrokeSegment(Painter& painter, Point from, Point to, float thickness, Color ink) {
    float const dx = to.x - from.x, dy = to.y - from.y;
    float const length = std::hypot(dx, dy);
    if (length < 0.001f || thickness < 0.001f) return;
    float const ox = -dy * thickness / (2 * length), oy = dx * thickness / (2 * length);
    painter.fillPolygon({Point{.x = from.x + ox, .y = from.y + oy}, Point{.x = to.x + ox, .y = to.y + oy},
                         Point{.x = to.x - ox, .y = to.y - oy}, Point{.x = from.x - ox, .y = from.y - oy}},
                        ink);
    painter.fillEllipse(from, thickness / 2, thickness / 2, ink);
    painter.fillEllipse(to, thickness / 2, thickness / 2, ink);
}
}  // namespace
VolumeButton::VolumeButton(float iconSize, float box, std::function<void()> click)
    : IconButton(L"", iconSize, box, std::move(click)), m_size(iconSize * 1.15f) {}
void VolumeButton::setLevel(float volume) {
    int level = 3;
    if (volume <= 0.001f)
        level = 0;
    else if (volume <= 0.30f)
        level = 1;
    else if (volume <= 0.70f)
        level = 2;
    if (level == m_level) return;
    bool const animate = m_level >= 0;
    m_level = level;
    float const muted = level == 0 ? 1.0f : 0.0f;
    if (animate)
        m_muted.animateTo(muted, 380, EaseLinear);
    else
        m_muted.set(muted);
    for (int i = 0; i < 3; ++i) {
        float const alpha = level >= i + 1 ? 1.0f : 0.25f;
        if (animate)
            m_bars[i].animateTo(alpha, 210);
        else
            m_bars[i].set(alpha);
    }
    invalidate();
}
void VolumeButton::paintGlyph(Painter& painter, Rect rect, Color ink) {
    float const size = m_size;
    Point const origin{.x = (rect.w - size) / 2, .y = (rect.h - size) / 2};
    auto const point = [&](float x, float y) { return Point{.x = origin.x + x * size, .y = origin.y + y * size}; };
    painter.fillPolygon({point(0.12f, 0.38f), point(0.30f, 0.38f), point(0.46f, 0.20f), point(0.46f, 0.80f),
                         point(0.30f, 0.62f), point(0.12f, 0.62f)},
                        ink);
    float const muted = m_muted.value();
    for (int bar = 0; bar < 3; ++bar) {
        float const alpha = m_bars[bar].value();
        Color const color = WithAlpha(ink, ink.a * (bar == 0 ? alpha : alpha + (1 - alpha) * muted));
        float const thickness = size * 0.05f * (bar == 0 ? 1 - muted : 1.0f);
        Point previous{};
        for (int sample = 0; sample < 18; ++sample) {
            float const t = static_cast<float>(sample) / 17;
            float const angle = (-45.0f + 90 * t) * 0.0174532925199433f;
            float const radius = 0.14f + static_cast<float>(bar) * 0.10f;
            Point const arc = point(0.46f + radius * std::cos(angle), 0.50f + radius * std::sin(angle));
            Point cross = point(0.72f, 0.50f);
            if (bar == 1)
                cross = point(0.62f + 0.20f * t, 0.40f + 0.20f * t);
            else if (bar == 2)
                cross = point(0.82f - 0.20f * t, 0.40f + 0.20f * t);
            Point const current{.x = arc.x + (cross.x - arc.x) * muted, .y = arc.y + (cross.y - arc.y) * muted};
            if (sample > 0) StrokeSegment(painter, previous, current, thickness, color);
            previous = current;
        }
    }
}
}  // namespace cr
