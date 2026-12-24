// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Cards.h"

#include "ui/DefaultArt.h"
#include "ui/Icons.h"
#include "util/I18n.h"

#include <algorithm>

namespace cr {

// ImageView
void ImageView::setBitmap(ComPtr<ID2D1Bitmap1> b) {
  if (b.Get() == m_bmp.Get()) return;
  m_bmp = std::move(b);
  m_brush.Reset();
  invalidate();
}

void ImageView::paint(Painter& p) {
  Rect const r = localBounds();
  float const rad = circle ? r.w / 2 : radius;
  if ((m_bmp == nullptr) && noArt) {
    DrawNoArt(p, r, rad);
    return;
  }
  if (m_bmp == nullptr) {
    p.fillRound(r, rad, Pal().highest);
    if ((placeholder != nullptr) && r.w >= 24) {
      TextStyle s;
      s.family = L"Vaporwave Icons";
      s.size = r.w * 0.42f;
      s.trim = false;
      s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
      auto const l = p.text().layout(placeholder, s, r.w, r.h);
      DWRITE_TEXT_METRICS tm{};
      l->GetMetrics(&tm);
      p.drawText(l.Get(), Point{.x = 0, .y = (r.h - tm.height) / 2}, Pal().outline);
    }
    return;
  }
  if ((m_brush == nullptr) || m_gen != H()->gfx().generation()) {
    m_gen = H()->gfx().generation();
    D2D1_BITMAP_BRUSH_PROPERTIES1 const bp = D2D1::BitmapBrushProperties1(
        D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR);
    p.dc()->CreateBitmapBrush(m_bmp.Get(), &bp, nullptr, &m_brush);
  }
  if (m_brush == nullptr) return;
  D2D1_SIZE_F const sz = m_bmp->GetSize();
  float const s = std::max(r.w / sz.width, r.h / sz.height);  // cover fit
  const float ox = (r.w - sz.width * s) / 2, oy = (r.h - sz.height * s) / 2;
  m_brush->SetTransform(D2D1::Matrix3x2F::Scale(s, s) * D2D1::Matrix3x2F::Translation(ox, oy));
  p.save();
  if (p.mirrored()) p.scale(-1, 1, r.w / 2, 0);  // a picture keeps its direction
  p.dc()->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0, 0, r.w, r.h), rad, rad),
                               m_brush.Get());
  p.restore();
}

// TrackRow
TrackRow::TrackRow() : m_img(std::make_shared<ImageView>(8.0f)) {
  m_img->placeholder = L"\xE007";
  TextStyle t;
  t.size = 14;
  t.weight = 600;
  TextStyle s;
  s.size = 12.5f;
  TextStyle d;
  d.size = 13.5f;
  TextStyle r;
  r.size = 13;
  r.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
  m_title = std::make_shared<Label>(L"", t);
  m_sub = std::make_shared<Label>(L"", s, true);
  m_album = std::make_shared<Label>(L"", d, true);
  m_dur = std::make_shared<Label>(L"", r, true);
  r.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  m_number = std::make_shared<Label>(L"", r, true);
  m_number->visible = false;
  add(m_img);
  add(m_number);
  add(m_title);
  add(m_sub);
  add(m_album);
  add(m_dur);
  m_more = std::make_shared<IconButton>(
      icon::More, 16.0f, 36.0f,
      [this] {
        if (onContext) onContext(m_more->toWindow(Point{.x = 0, .y = 36}));
      },
      false, L"Segoe Fluent Icons");
  m_more->a11y.name = Tr(L"More");
  m_more->tooltip = Tr(L"More");
  add(m_more);
  a11y.role = Role::ListItem;
  focusable = true;
}
void TrackRow::arrange(Rect r) {
  m_bounds = r;
  m_cache.touch();
  m_img->arrange(Rect{.x = 12, .y = 8, .w = 40, .h = 40});
  m_number->arrange(Rect{.x = 12, .y = 18, .w = 40, .h = 20});
  m_more->arrange(Rect{.x = r.w - 48, .y = 10, .w = 36, .h = 36});
  float const right = r.w - 56;
  m_dur->arrange(Rect{.x = right - 56 - (m_showHeart ? 40.0f : 0.0f), .y = 18, .w = 56, .h = 20});
  float const albumX = std::max(r.w * 0.52f, 380.0f);
  bool const showAlbum = albumColumn && r.w > 760;
  m_album->visible = showAlbum;
  if (showAlbum)
    m_album->arrange(
        Rect{.x = albumX,
             .y = 17,
             .w = std::max(40.0f, right - 56 - (m_showHeart ? 40.0f : 0.0f) - 24 - albumX),
             .h = 20});
  float const tw = (showAlbum ? albumX - 24 : right - 56 - (m_showHeart ? 40.0f : 0.0f) - 24) - 64;
  m_title->arrange(Rect{.x = 64, .y = 8, .w = std::max(40.0f, tw), .h = 20});
  m_sub->arrange(Rect{.x = 64, .y = 29, .w = std::max(40.0f, tw), .h = 18});
}
void TrackRow::paint(Painter& p) {
  float const current = m_currentAmount.value();
  Color const ink = Mix(Pal().text, Pal().primary, current);
  if (ink.r != m_titleInk.r || ink.g != m_titleInk.g || ink.b != m_titleInk.b ||
      current != m_paintedCurrent) {
    m_titleInk = ink;
    m_paintedCurrent = current;
    m_title->setColor(ink);
    m_number->setColor(Mix(Pal().textDim, Pal().primary, current));
    m_cache.touch();
  }
  if (m_removalStart > 0) {
    float const progress = EaseFastOutSlowIn(
        static_cast<float>(std::clamp((FrameTimeMs() - m_removalStart) / kRemovalMs, 0.0, 1.0)));
    p.pushClip(localBounds());
    p.pushOpacity(1 - progress, localBounds());
    p.save();
    p.translate(-12 * progress, 0);
    paintLive(p);
    p.restore();
    p.popOpacity();
    p.popClip();
    invalidateLayout();
    return;
  }
  bool const settled = m_hover.value() == 0.0f && !m_hover.moving() && m_ringStart <= 0 &&
                       !m_ringPresence.moving() && m_more->atRest() && !m_currentAmount.moving();
  m_cache.paint(p, Size{.w = m_bounds.w, .h = m_bounds.h}, settled,
                [this](Painter& q) { paintLive(q); });
}
void TrackRow::paintLive(Painter& p) {
  float const hv = m_hover.value();
  if (m_highlight) p.fillRound(localBounds(), 12, Pal().primarySoft);
  float const current = m_currentAmount.value();
  if (current > 0)
    p.fillRound(localBounds(), 12, WithAlpha(Pal().primaryFaint, Pal().primaryFaint.a * current));
  if (hv > 0.01f)
    p.fillRound(localBounds(), 12,
                WithAlpha(Pal().dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1}
                                     : Color{.r = 0, .g = 0, .b = 0, .a = 1},
                          0.06f * hv * (1 - current)));
  paintChildren(p);
  if (m_showHeart) {
    Rect const h = heartRect();
    TextStyle s;
    s.family = L"Vaporwave Icons";
    s.size = 20;
    s.trim = false;
    s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    auto const l = p.text().layout(m_fav ? L"\xE00B" : L"\xE00C", s, h.w, h.h);
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    p.drawText(l.Get(), Point{.x = h.x, .y = h.y + (h.h - tm.height) / 2},
               m_fav ? Pal().primary : WithAlpha(Pal().textDim, 0.55f + 0.45f * hv));
    float const presence = m_ringPresence.value();
    if (presence > 0) {  // keep the outgoing ring alive while cancellation animates
      float const prog =
          static_cast<float>(std::clamp((FrameTimeMs() - m_ringDrawStart) / kRingMs, 0.0, 1.0));
      const float cx = h.x + h.w / 2, cy = h.y + h.h / 2;
      float const rad = (h.w / 2 - 1) * (0.85f + 0.15f * presence);
      const float circ = 6.2831853f * rad, w = 2.0f;
      D2D1_STROKE_STYLE_PROPERTIES const sp = D2D1::StrokeStyleProperties(
          D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND,
          10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
      float dashes[2] = {std::max(0.01f, circ * (1.0f - prog) / w), circ / w + 4};
      ComPtr<ID2D1StrokeStyle> st;
      ComPtr<ID2D1Factory> fac;
      p.dc()->GetFactory(&fac);
      ComPtr<ID2D1Factory1> fac1;
      fac.As(&fac1);
      if ((fac1 != nullptr) && SUCCEEDED(fac1->CreateStrokeStyle(sp, dashes, 2, &st))) {
        p.strokeCircle(Point{.x = cx, .y = cy}, rad, w, st.Get(),
                       WithAlpha(Pal().primary, presence), -90.0f);
      }
      invalidate();  // keep animating while it runs
    }
  }
}
void TrackRow::hover(bool on) {
  if (!on) H()->setCursor(IDC_ARROW);
  m_hover.animateTo(on ? 1.0f : 0.0f, on ? 145.0f : 180.0f);
  invalidate();
}
void TrackRow::resetInteraction() {
  m_hover.set(0);
  m_down = false;
  m_cache.touch();
}
bool TrackRow::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Move) {
    if (!m_more->bounds().contains(e.pos))
      H()->setCursor(m_showHeart && heartRect().contains(e.pos) ? IDC_HAND : IDC_ARROW);
    if (m_down) {
      invalidate();
      return true;
    }
  }
  if (e.type == PointerEvent::Leave && m_down) {
    m_down = false;
    invalidate();
    return true;
  }
  if (m_removalStart > 0) return true;
  if (e.type == PointerEvent::Down && e.button == 1) {
    m_down = true;
    H()->capture(this);
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1) {
    if (!m_down) return false;
    m_down = false;
    H()->capture(nullptr);
    invalidate();
  }
  if (e.type == PointerEvent::Up && e.button == 1 && m_showHeart && heartRect().contains(e.pos)) {
    if (onHeart) onHeart();
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
    if (onClick) onClick();
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 2 && localBounds().contains(e.pos)) {
    if (onContext) onContext(toWindow(e.pos));
    return true;
  }
  return e.type == PointerEvent::Down && (e.button == 1 || e.button == 2);
}
void TrackRow::setRemovalStart(double start) {
  m_removalStart = start;
  focusable = a11y.enabled = start <= 0;
  m_more->setEnabled(start <= 0);
}
Widget* TrackRow::hitTest(Point point) {
  if (m_removalStart > 0) return localBounds().contains(point) ? this : nullptr;
  return Widget::hitTest(point);
}
void TrackRow::setHeart(bool show, bool filled, double ringStartMs) {
  if (m_showHeart != show) {
    m_showHeart = show;
    // the duration and the texts make room for the heart: place them now, not at some later
    // layout pass, or the first frames draw the duration under the heart
    if (m_bounds.w > 0) arrange(m_bounds);
    invalidateLayout();
  }
  m_fav = filled;
  if (ringStartMs != m_ringStart) {
    if (ringStartMs > 0) m_ringDrawStart = ringStartMs;
    m_ringPresence.animateTo(ringStartMs > 0 ? 1.0f : 0.0f, 180);
  }
  m_ringStart = ringStartMs;
  m_cache.touch();
  invalidate();
}
void TrackRow::setCurrent(bool cur) {
  if (!m_currentReady) {
    m_currentAmount.set(cur ? 1.0f : 0.0f);
    m_currentReady = true;
  } else if (cur != m_current) {
    m_currentAmount.animateTo(cur ? 1.0f : 0.0f, 240);
  } else {
    return;
  }
  m_current = cur;
  m_cache.touch();
  m_number->style.weight = cur ? 700 : 400;
  m_number->accent = false;
  invalidate();
}
void TrackRow::setNumber(const std::wstring& number) {
  m_number->setTextNoLayout(number);
  m_number->visible = !number.empty();
  m_img->visible = number.empty();
  m_cache.touch();
}
void TrackRow::setData(const ItemData& d, bool fav) {
  if (d.identity != m_identity ||
      ((d.identity == 0u) && (d.title != m_title->text() || d.subtitle != m_sub->text()))) {
    m_identity = d.identity;
    m_ringStart = m_ringDrawStart = 0;
    m_ringPresence.set(0);
    m_currentReady = false;
    m_currentAmount.set(0);
    m_current = false;
  }
  // Preserve input capture when a notification rebinds the same track.
  if (!m_currentReady) {
    if (m_down) H()->capture(nullptr);
    m_down = false;
  }
  m_cache.touch();
  m_title->setTextNoLayout(d.title);
  m_sub->setTextNoLayout(d.subtitle);
  m_album->setTextNoLayout(d.extra);
  m_dur->setTextNoLayout(d.duration);
  m_fav = fav;
  a11y.name = d.title + L", " + d.subtitle;
  if (m_number->visible) a11y.name = Fmt(L"Track {}, {}", m_number->text(), a11y.name);
  m_key = d.imageKey;
  uint64_t const token = ++m_token;
  m_img->setBitmap(nullptr);
  m_img->noArt = m_key.empty();
  if (m_key.empty()) return;
  if (auto const b = H()->images().peek(m_key)) {
    m_img->setBitmap(b);
    return;
  }
  std::weak_ptr<TrackRow> const wk = std::static_pointer_cast<TrackRow>(shared_from_this());
  std::string const key = m_key;
  H()->images().request(key, d.imageLoader, [wk, key = key, token]() {
    auto const self = wk.lock();
    if (self && H() && token == self->m_token && key == self->m_key) {
      self->m_img->setBitmap(H()->images().peek(key));
      self->m_cache.touch();
    }
  });
}

}  // namespace cr
