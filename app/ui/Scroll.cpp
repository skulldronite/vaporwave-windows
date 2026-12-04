#include "ui/Scroll.h"

#include <algorithm>
#include <cmath>

namespace cr {

// ------------------------------------------------------------------------------------------------ ScrollView
void ScrollView::setContent(const std::shared_ptr<Widget>& c) {
    if (m_content) remove(m_content.get());
    m_content = c;
    if (c) add(c);
}

void ScrollView::arrange(Rect r) {
    m_bounds = r;
    if (!m_content) return;
    float w = r.w - 12;  // room for the scroll bar
    if (m_content->maxWidth >= 0) w = std::min(w, m_content->maxWidth);
    Size const d = m_content->desired(Size{.w = w, .h = 1e6f});
    m_contentH = d.h;
    m_pos = std::clamp(m_pos, 0.0f, maxOffset());
    m_target = std::clamp(m_target, 0.0f, maxOffset());
    float const top = centerVertically && m_contentH < r.h ? (r.h - m_contentH) / 2 : 0.0f;
    m_offX = (r.w - 12 - w) / 2;
    m_offY = top;
    m_content->arrange(
        Rect{.x = m_offX, .y = m_offY - m_pos, .w = w, .h = m_contentH});  // a width-limited page sits in the middle
    if (auto* v = dynamic_cast<ViewportAware*>(m_content.get())) v->setViewport(m_pos, r.h);
}

void ScrollView::scrollTo(float y, bool animate) {
    m_target = std::clamp(y, 0.0f, maxOffset());
    if (!animate) {
        m_pos = m_target;
        if (m_content) {
            m_content->setPosition(m_offX, m_offY - m_pos);
            if (auto* viewport = dynamic_cast<ViewportAware*>(m_content.get()))
                viewport->setViewport(m_pos, m_bounds.h);
        }
    }
    m_last = NowMs();
    touch();
    invalidate();
}

void ScrollView::touch() {
    m_barUntil = NowMs() + 900;
    m_bar.animateTo(1, 120);
}

Rect ScrollView::thumbRect() const {
    float const mx = maxOffset();
    if (mx <= 0) return Rect{};
    float const track = m_bounds.h - 8;
    float const len = std::max(36.0f, track * m_bounds.h / m_contentH);
    float const y = 4 + (track - len) * (m_pos / mx);
    return Rect{.x = m_bounds.w - 10, .y = y, .w = 6, .h = len};
}

void ScrollView::paint(Painter& p) {
    double const now = FrameTimeMs();
    bool moving = false;
    if (std::fabs(m_target - m_pos) > 0.01f) {
        float const dt = static_cast<float>(std::clamp(now - m_last, 1.0, 50.0));
        m_pos += (m_target - m_pos) * (1.0f - std::exp(-dt / 55.0f));  // eases toward where the wheel / bar asked to go
        if (std::fabs(m_target - m_pos) < 0.25f) m_pos = m_target;
        moving = m_pos != m_target;
    }
    m_last = now;
    if (m_content) {
        m_content->setPosition(m_offX, m_offY - m_pos);
        if (auto* v = dynamic_cast<ViewportAware*>(m_content.get())) v->setViewport(m_pos, m_bounds.h);
    }
    p.pushClip(localBounds());
    paintChildren(p);
    p.popClip();

    // scroll bar: appears while scrolling or hovering, then fades
    bool const wantBar = m_dragging || m_hovered || now < m_barUntil || moving;
    if (!wantBar && m_bar.target() > 0) m_bar.animateTo(0, 300);
    float const a = m_bar.value();
    Rect const t = thumbRect();
    if (a > 0.01f && t.h > 0) {
        Rect hit = t;
        float const grow = (m_overBar || m_dragging) ? 3.0f : 0.0f;
        hit.x -= grow;
        hit.w += grow;
        p.fillRound(hit, hit.w / 2, WithAlpha(Pal().text, 0.28f * a * (m_dragging ? 1.6f : 1.0f)));
        if (m_dragging && bubbleText) {
            std::wstring const s = bubbleText(m_pos);
            if (!s.empty()) {
                TextStyle st;
                st.size = 22;
                st.weight = 700;
                st.align = DWRITE_TEXT_ALIGNMENT_CENTER;
                st.trim = false;
                auto const l = p.text().layout(s, st, 56);
                Rect const b{.x = t.x - 70, .y = t.y + t.h / 2 - 28, .w = 56, .h = 56};
                p.fillRound(b, 16, Pal().highest);
                p.drawText(l.Get(), Point{.x = b.x, .y = b.y + 12}, Pal().text);
            }
        }
    }
    if (moving || (now < m_barUntil) || m_bar.moving()) invalidate();
}

bool ScrollView::pointer(const PointerEvent& e) {
    Rect const t = thumbRect();
    Rect const hitBar{.x = m_bounds.w - 16, .y = 0, .w = 16, .h = m_bounds.h};
    switch (e.type) {
    case PointerEvent::Wheel:
        m_target = std::clamp(m_target - e.wheel * 96.0f, 0.0f, maxOffset());
        m_last = NowMs();
        touch();
        invalidate();
        return true;
    case PointerEvent::Move: {
        bool const over = hitBar.contains(e.pos) && t.h > 0;
        if (m_dragging) {
            const float mx = maxOffset(), track = m_bounds.h - 8 - t.h;
            if (track > 1) {
                m_target = m_pos = std::clamp((e.pos.y - m_dragGrab - 4) / track * mx, 0.0f, mx);
            }
            invalidate();
            return true;
        }
        if (over != m_overBar) {
            m_overBar = over;
            touch();
            invalidate();
        }
        return false;
    }
    case PointerEvent::Down:
        if (e.button == 1 && hitBar.contains(e.pos) && t.h > 0) {
            m_dragging = true;
            if (e.pos.y >= t.y && e.pos.y <= t.y + t.h)
                m_dragGrab = e.pos.y - t.y;
            else {
                m_dragGrab = t.h / 2;
                const float mx = maxOffset(), track = m_bounds.h - 8 - t.h;
                m_target = m_pos = std::clamp((e.pos.y - m_dragGrab - 4) / std::max(1.0f, track) * mx, 0.0f, mx);
            }
            H()->capture(this);
            touch();
            invalidate();
            return true;
        }
        return false;
    case PointerEvent::Up:
        if (m_dragging) {
            m_dragging = false;
            H()->capture(nullptr);
            touch();
            invalidate();
            return true;
        }
        return false;
    default:
        return false;
    }
}

void ScrollView::hover(bool on) {
    m_hovered = on;
    if (on) touch();
    invalidate();
}

// ------------------------------------------------------------------------------------------------ VirtualItems
void VirtualItems::setCount(int n) {
    m_count = std::max(0, n);
    for (auto const& kv : m_live) {
        m_pool.push_back(kv.second);
    }
    for (const auto& w : m_pool)
        std::erase(m_kids, w);
    m_live.clear();
    m_first = 0;
    m_last = -1;
    invalidateLayout();
}

void VirtualItems::computeLayout(float availableWidth) {
    float const w = std::max(1.0f, availableWidth - padding.l - padding.r);
    if (grid) {
        m_cols = std::max(1, static_cast<int>(std::floor((w + gapX) / (cellWidth + gapX))));
        m_cellW = (w - gapX * static_cast<float>(m_cols - 1)) / static_cast<float>(m_cols);
    } else {
        m_cols = 1;
        m_cellW = w;
    }
    if (cellHeight) itemHeight = cellHeight(m_cellW);
    m_rowH = itemHeight + gapY;
    int const rows = m_count / m_cols + (m_count % m_cols != 0 ? 1 : 0);
    m_totalH = rows > 0 ? static_cast<float>(rows) * m_rowH - gapY : 0;
    m_totalH += padding.t + padding.b;
}

Rect VirtualItems::cellRect(int index) const {
    const int row = index / m_cols, col = index % m_cols;
    return Rect{.x = padding.l + static_cast<float>(col) * (m_cellW + gapX),
                .y = padding.t + static_cast<float>(row) * m_rowH,
                .w = m_cellW,
                .h = itemHeight};
}

Size VirtualItems::measure(Size avail) {
    computeLayout(avail.w);
    return Size{.w = avail.w, .h = m_totalH};
}

void VirtualItems::arrange(Rect r) {
    bool const widthChanged = std::fabs(r.w - m_bounds.w) > 0.5f;
    m_bounds = r;
    computeLayout(r.w);
    if (widthChanged) {  // the columns changed: place every visible item again
        for (auto const& kv : m_live)
            kv.second->arrange(cellRect(kv.first));
        m_first = 0;
        m_last = -1;
    }
    realize();
}

void VirtualItems::setViewport(float top, float viewHeight) {
    if (top == m_vTop && viewHeight == m_vH) return;
    m_vTop = top;
    m_vH = viewHeight;
    realize();
}

Widget* VirtualItems::realized(int index) {
    auto const it = m_live.find(index);
    return it == m_live.end() ? nullptr : it->second.get();
}

void VirtualItems::rebind() {
    for (auto const& kv : m_live)
        if (bind) bind(*kv.second, kv.first);
    invalidate();
}

void VirtualItems::realize() {
    if (!create || m_count <= 0 || m_rowH <= 0) {
        return;
    }
    int const rowFirst = std::max(0, static_cast<int>(std::floor((m_vTop - padding.t) / m_rowH)) - 1);
    int const rowLast = static_cast<int>(std::floor((m_vTop + m_vH - padding.t) / m_rowH)) + 1;
    const int first = rowFirst * m_cols, last = std::min(m_count - 1, (rowLast + 1) * m_cols - 1);
    if (first == m_first && last == m_last) return;
    // retire what scrolled away
    for (auto it = m_live.begin(); it != m_live.end();) {
        if (it->first < first || it->first > last) {
            std::shared_ptr<Widget> const w = it->second;
            std::erase(m_kids, w);
            m_pool.push_back(w);
            it = m_live.erase(it);
        } else
            ++it;
    }
    // bring in what scrolled into view
    for (int i = first; i <= last; ++i) {
        if (m_live.contains(i)) continue;
        std::shared_ptr<Widget> w;
        if (!m_pool.empty()) {
            w = m_pool.back();
            m_pool.pop_back();
        } else
            w = create();
        w->setParentRaw(this);
        m_kids.push_back(w);
        m_live[i] = w;
        w->arrange(cellRect(i));
        if (bind) bind(*w, i);
    }
    m_first = first;
    m_last = last;
    invalidate();
}

}  // namespace cr

namespace cr {
Widget* VirtualItems::hitTest(Point local) {
    if (!visible || !localBounds().contains(local)) return nullptr;
    const float hx = grid ? gapX / 2 : 0, hy = gapY / 2 + 0.5f;
    for (auto& [idx, k] : m_live) {
        if (!k->visible) continue;
        Rect const b = k->bounds();
        if (local.x < b.x - hx || local.x >= b.x + b.w + hx || local.y < b.y - hy || local.y >= b.y + b.h + hy)
            continue;
        Point const in{.x = std::clamp(local.x, b.x, b.x + b.w - 0.01f) - b.x,
                       .y = std::clamp(local.y, b.y, b.y + b.h - 0.01f) - b.y};
        if (Widget* h = k->hitTest(in)) return h;
        return k.get();
    }
    return this;
}
}  // namespace cr
