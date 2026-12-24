// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Scroll.h"

#include <algorithm>
#include <cmath>

namespace cr {

// ScrollView
void ScrollView::setContent(const std::shared_ptr<Widget>& c) {
  if (m_content) remove(m_content.get());
  m_content = c;
  if (c) add(c);
}

void ScrollView::arrange(Rect r) {
  m_bounds = r;
  if (!m_content) return;
  float gutter = reserveScrollbar ? 12.0f : 0.0f;
  float w = std::max(0.0f, r.w - gutter);
  if (m_content->maxWidth >= 0) w = std::min(w, m_content->maxWidth);
  Size d = m_content->desired(Size{.w = w, .h = 1e6f});
  if (!reserveScrollbar && d.h > r.h) {
    gutter = 12;
    w = std::max(0.0f, r.w - gutter);
    if (m_content->maxWidth >= 0) w = std::min(w, m_content->maxWidth);
    d = m_content->desired(Size{.w = w, .h = 1e6f});
  }
  m_contentH = d.h;
  m_pos = std::clamp(m_pos, 0.0f, maxOffset());
  m_target = std::clamp(m_target, 0.0f, maxOffset());
  float const top = centerVertically && m_contentH < r.h ? (r.h - m_contentH) / 2 : 0.0f;
  m_offX = (r.w - gutter - w) / 2;
  m_offY = top;
  m_content->arrange(Rect{.x = m_offX,
                          .y = m_offY - m_pos,
                          .w = w,
                          .h = m_contentH});  // a width-limited page sits in the middle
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
  bool animating = false;
  if (std::fabs(m_target - m_pos) > 0.01f) {
    float const dt = static_cast<float>(std::clamp(now - m_last, 1.0, 50.0));
    m_pos += (m_target - m_pos) *
             (1.0f - std::exp(-dt / 55.0f));  // eases toward where the wheel / bar asked to go
    if (std::fabs(m_target - m_pos) < 0.25f) m_pos = m_target;
    animating = m_pos != m_target;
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
  bool const wantBar = m_dragging || m_hovered || now < m_barUntil || animating;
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
  if (animating || (now < m_barUntil) || m_bar.moving()) invalidate();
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
          m_target = m_pos =
              std::clamp((e.pos.y - m_dragGrab - 4) / std::max(1.0f, track) * mx, 0.0f, mx);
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

bool ScrollView::key(const KeyEvent& e) {
  if (e.ctrl || e.alt || e.shift || (e.vk != VK_UP && e.vk != VK_DOWN)) return false;
  scrollTo(m_target + (e.vk == VK_UP ? -58.0f : 58.0f));
  return true;
}

void ScrollView::captureLost() {
  if (!m_dragging) return;
  m_dragging = false;
  touch();
  invalidate();
}

void ScrollView::hover(bool on) {
  m_hovered = on;
  if (on) touch();
  invalidate();
}
}  // namespace cr
