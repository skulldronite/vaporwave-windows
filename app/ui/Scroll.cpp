#include "ui/Scroll.h"

#include <algorithm>
#include <cmath>

namespace cr {

// ------------------------------------------------------------------------------------------------ ScrollView
void ScrollView::setContent(std::shared_ptr<Widget> c) {
    if (m_content) remove(m_content.get());
    m_content = c;
    if (c) add(c);
}

void ScrollView::arrange(Rect r) {
    m_bounds = r;
    if (!m_content) return;
    float w = r.w - 12;  // room for the scroll bar
    if (m_content->maxWidth >= 0) w = std::min(w, m_content->maxWidth);
    Size d = m_content->desired(Size{w, 1e6f});
    m_contentH = d.h;
    m_pos = std::clamp(m_pos, 0.0f, maxOffset());
    m_target = std::clamp(m_target, 0.0f, maxOffset());
    float top = centerVertically && m_contentH < r.h ? (r.h - m_contentH) / 2 : 0.0f;
    m_offX = (r.w - 12 - w) / 2;
    m_offY = top;
    m_content->arrange(Rect{m_offX, m_offY - m_pos, w, m_contentH});  // a width-limited page sits in the middle
    if (auto* v = dynamic_cast<ViewportAware*>(m_content.get())) v->setViewport(m_pos, r.h);
}

void ScrollView::scrollTo(float y, bool animate) {
    m_target = std::clamp(y, 0.0f, maxOffset());
    if (!animate) m_pos = m_target;
    m_last = NowMs();
    touch();
    invalidate();
}

void ScrollView::touch() {
    m_barUntil = NowMs() + 900;
    m_bar.animateTo(1, 120);
}

Rect ScrollView::thumbRect() const {
    float mx = maxOffset();
    if (mx <= 0) return Rect{};
    float track = m_bounds.h - 8;
    float len = std::max(36.0f, track * m_bounds.h / m_contentH);
    float y = 4 + (track - len) * (m_pos / mx);
    return Rect{m_bounds.w - 10, y, 6, len};
}

void ScrollView::paint(Painter& p) {
    double now = FrameTimeMs();
    bool moving = false;
    if (std::fabs(m_target - m_pos) > 0.01f) {
        float dt = (float)std::clamp(now - m_last, 1.0, 50.0);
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
    bool wantBar = m_dragging || m_hovered || now < m_barUntil || moving;
    if (!wantBar && m_bar.target() > 0) m_bar.animateTo(0, 300);
    float a = m_bar.value();
    Rect t = thumbRect();
    if (a > 0.01f && t.h > 0) {
        Rect hit = t;
        float grow = (m_overBar || m_dragging) ? 3.0f : 0.0f;
        hit.x -= grow;
        hit.w += grow;
        p.fillRound(hit, hit.w / 2, WithAlpha(Pal().text, 0.28f * a * (m_dragging ? 1.6f : 1.0f)));
        if (m_dragging && bubbleText) {
            std::wstring s = bubbleText(m_pos);
            if (!s.empty()) {
                TextStyle st;
                st.size = 22;
                st.weight = 700;
                st.align = DWRITE_TEXT_ALIGNMENT_CENTER;
                st.trim = false;
                auto l = p.text().layout(s, st, 56);
                Rect b{t.x - 70, t.y + t.h / 2 - 28, 56, 56};
                p.fillRound(b, 16, Pal().highest);
                p.drawText(l.Get(), Point{b.x, b.y + 12}, Pal().text);
            }
        }
    }
    if (moving || (now < m_barUntil) || m_bar.moving()) invalidate();
}

bool ScrollView::pointer(const PointerEvent& e) {
    Rect t = thumbRect();
    Rect hitBar{m_bounds.w - 16, 0, 16, m_bounds.h};
    switch (e.type) {
    case PointerEvent::Wheel:
        m_target = std::clamp(m_target - e.wheel * 96.0f, 0.0f, maxOffset());
        m_last = NowMs();
        touch();
        invalidate();
        return true;
    case PointerEvent::Move: {
        bool over = hitBar.contains(e.pos) && t.h > 0;
        if (m_dragging) {
            float mx = maxOffset(), track = m_bounds.h - 8 - t.h;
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
                float mx = maxOffset(), track = m_bounds.h - 8 - t.h;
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
    m_count = n;
    for (auto& kv : m_live) {
        m_pool.push_back(kv.second);
    }
    for (auto& w : m_pool) {
        for (size_t i = 0; i < m_kids.size(); ++i)
            if (m_kids[i] == w) {
                m_kids.erase(m_kids.begin() + i);
                break;
            }
    }
    m_live.clear();
    m_first = 0;
    m_last = -1;
    invalidateLayout();
}

void VirtualItems::computeLayout(float availableWidth) {
    float w = std::max(1.0f, availableWidth - padding.l - padding.r);
    if (grid) {
        m_cols = std::max(1, (int)std::floor((w + gapX) / (cellWidth + gapX)));
        m_cellW = (w - gapX * (m_cols - 1)) / m_cols;
    } else {
        m_cols = 1;
        m_cellW = w;
    }
    if (cellHeight) itemHeight = cellHeight(m_cellW);
    m_rowH = itemHeight + gapY;
    int rows = (m_count + m_cols - 1) / m_cols;
    m_totalH = rows > 0 ? rows * m_rowH - gapY : 0;
    m_totalH += padding.t + padding.b;
}

Rect VirtualItems::cellRect(int index) const {
    int row = index / m_cols, col = index % m_cols;
    return Rect{padding.l + col * (m_cellW + gapX), padding.t + row * m_rowH, m_cellW, itemHeight};
}

Size VirtualItems::measure(Size avail) {
    computeLayout(avail.w);
    return Size{avail.w, m_totalH};
}

void VirtualItems::arrange(Rect r) {
    bool widthChanged = std::fabs(r.w - m_bounds.w) > 0.5f;
    m_bounds = r;
    computeLayout(r.w);
    if (widthChanged) {  // the columns changed: place every visible item again
        for (auto& kv : m_live)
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
    auto it = m_live.find(index);
    return it == m_live.end() ? nullptr : it->second.get();
}

void VirtualItems::rebind() {
    for (auto& kv : m_live)
        if (bind) bind(*kv.second, kv.first);
    invalidate();
}

void VirtualItems::realize() {
    if (!create || m_count <= 0 || m_rowH <= 0) {
        return;
    }
    int rowFirst = std::max(0, (int)std::floor((m_vTop - padding.t) / m_rowH) - 1);
    int rowLast = (int)std::floor((m_vTop + m_vH - padding.t) / m_rowH) + 1;
    int first = rowFirst * m_cols, last = std::min(m_count - 1, (rowLast + 1) * m_cols - 1);
    if (first == m_first && last == m_last) return;
    // retire what scrolled away
    for (auto it = m_live.begin(); it != m_live.end();) {
        if (it->first < first || it->first > last) {
            std::shared_ptr<Widget> w = it->second;
            for (size_t i = 0; i < m_kids.size(); ++i)
                if (m_kids[i] == w) {
                    m_kids.erase(m_kids.begin() + i);
                    break;
                }
            m_pool.push_back(w);
            it = m_live.erase(it);
        } else
            ++it;
    }
    // bring in what scrolled into view
    for (int i = first; i <= last; ++i) {
        if (m_live.count(i)) continue;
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
    float hx = grid ? gapX / 2 : 0, hy = gapY / 2 + 0.5f;
    for (auto& [idx, k] : m_live) {
        if (!k->visible) continue;
        Rect b = k->bounds();
        if (local.x < b.x - hx || local.x >= b.x + b.w + hx || local.y < b.y - hy || local.y >= b.y + b.h + hy)
            continue;
        Point in{std::clamp(local.x, b.x, b.x + b.w - 0.01f) - b.x, std::clamp(local.y, b.y, b.y + b.h - 0.01f) - b.y};
        if (Widget* h = k->hitTest(in)) return h;
        return k.get();
    }
    return this;
}
}  // namespace cr
