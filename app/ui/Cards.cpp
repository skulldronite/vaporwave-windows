#include "ui/Cards.h"

#include "ui/DefaultArt.h"

#include <algorithm>

namespace cr {

// ------------------------------------------------------------------------------------------------ ImageView
void ImageView::setBitmap(ComPtr<ID2D1Bitmap1> b) {
    if (b.Get() == m_bmp.Get()) return;
    m_bmp = std::move(b);
    m_brush.Reset();
    invalidate();
}

void ImageView::paint(Painter& p) {
    Rect r = localBounds();
    float rad = circle ? r.w / 2 : radius;
    if (!m_bmp && noArt) {
        DrawNoArt(p, r, rad);
        return;
    }
    if (!m_bmp) {
        p.fillRound(r, rad, Pal().highest);
        if (placeholder && r.w >= 24) {
            TextStyle s;
            s.family = L"Vaporwave Icons";
            s.size = r.w * 0.42f;
            s.trim = false;
            s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
            auto l = p.text().layout(placeholder, s, r.w, r.h);
            DWRITE_TEXT_METRICS tm{};
            l->GetMetrics(&tm);
            p.drawText(l.Get(), Point{0, (r.h - tm.height) / 2}, Pal().outline);
        }
        return;
    }
    if (!m_brush || m_gen != H()->gfx().generation()) {
        m_gen = H()->gfx().generation();
        D2D1_BITMAP_BRUSH_PROPERTIES1 bp = D2D1::BitmapBrushProperties1(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP,
                                                                        D2D1_INTERPOLATION_MODE_LINEAR);
        p.dc()->CreateBitmapBrush(m_bmp.Get(), &bp, nullptr, &m_brush);
    }
    if (!m_brush) return;
    D2D1_SIZE_F sz = m_bmp->GetSize();
    float s = std::max(r.w / sz.width, r.h / sz.height);  // cover fit
    float ox = (r.w - sz.width * s) / 2, oy = (r.h - sz.height * s) / 2;
    m_brush->SetTransform(D2D1::Matrix3x2F::Scale(s, s) * D2D1::Matrix3x2F::Translation(ox, oy));
    p.dc()->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0, 0, r.w, r.h), rad, rad), m_brush.Get());
}

// ------------------------------------------------------------------------------------------------ CoverCard
CoverCard::CoverCard(bool circle) {
    m_img = std::make_shared<ImageView>(14.0f);
    m_img->circle = circle;
    TextStyle t;
    t.size = 14;
    t.weight = 600;
    if (circle) t.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    TextStyle s;
    s.size = 12.5f;
    if (circle) s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    m_title = std::make_shared<Label>(L"", t);
    m_sub = std::make_shared<Label>(L"", s, true);
    add(m_img);
    add(m_title);
    add(m_sub);
    a11y.role = Role::ListItem;
    focusable = true;
}
void CoverCard::arrange(Rect r) {
    m_bounds = r;
    const float pad = 10;
    float side = std::max(10.0f, r.w - 2 * pad);
    m_img->arrange(Rect{pad, pad, side, side});
    m_title->arrange(Rect{pad, pad + side + 10, side, 20});
    m_sub->arrange(Rect{pad, pad + side + 30, side, 18});
}
void CoverCard::paint(Painter& p) {
    float hv = m_hover.value();
    if (hv > 0.01f)
        p.fillRound(localBounds(), 18, WithAlpha(Pal().dark ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1}, 0.07f * hv));
    paintChildren(p);
}
void CoverCard::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    invalidate();
}
bool CoverCard::pointer(const PointerEvent& e) {
    if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
        if (onClick) onClick();
        return true;
    }
    if (e.type == PointerEvent::Up && e.button == 2 && localBounds().contains(e.pos) && onContext) {
        onContext(toWindow(e.pos));
        return true;
    }
    return e.type == PointerEvent::Down && (e.button == 1 || (e.button == 2 && onContext));
}
void CoverCard::setData(const ItemData& d) {
    m_title->setTextNoLayout(d.title);
    m_sub->setTextNoLayout(d.subtitle);
    a11y.name = d.title + L", " + d.subtitle;
    m_key = d.imageKey;
    uint64_t token = ++m_token;
    m_img->setBitmap(nullptr);
    m_img->noArt = m_key.empty();
    if (m_key.empty()) return;
    if (auto b = H()->images().peek(m_key)) {
        m_img->setBitmap(b);
        return;
    }
    std::weak_ptr<CoverCard> wk = std::static_pointer_cast<CoverCard>(shared_from_this());
    std::string key = m_key;
    H()->images().request(key, d.imageLoader, [wk, key, token]() {
        // the card may have been given another item (or destroyed) while the picture was decoding
        auto self = wk.lock();
        if (self && H() && token == self->m_token && key == self->m_key)
            self->m_img->setBitmap(H()->images().peek(key));
    });
}

// ------------------------------------------------------------------------------------------------ TrackRow
TrackRow::TrackRow() {
    m_img = std::make_shared<ImageView>(8.0f);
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
    add(m_img);
    add(m_title);
    add(m_sub);
    add(m_album);
    add(m_dur);
    a11y.role = Role::ListItem;
    focusable = true;
}
void TrackRow::arrange(Rect r) {
    m_bounds = r;
    m_img->arrange(Rect{12, 8, 40, 40});
    float right = r.w - 16;
    m_dur->arrange(Rect{right - 56, 18, 56, 20});
    float albumX = std::max(r.w * 0.52f, 380.0f);
    bool showAlbum = r.w > 760;
    m_album->visible = showAlbum;
    if (showAlbum) m_album->arrange(Rect{albumX, 17, std::max(40.0f, right - 56 - 60 - albumX), 20});
    float tw = (showAlbum ? albumX - 24 : right - 56 - 24) - 64;
    m_title->arrange(Rect{64, 8, std::max(40.0f, tw), 20});
    m_sub->arrange(Rect{64, 29, std::max(40.0f, tw), 18});
}
void TrackRow::paint(Painter& p) {
    float hv = m_hover.value();
    if (m_current) p.fillRound(localBounds(), 12, Pal().primaryFaint);
    if (hv > 0.01f)
        p.fillRound(localBounds(), 12, WithAlpha(Pal().dark ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1}, 0.06f * hv));
    paintChildren(p);
    if (m_showHeart) {
        Rect h = heartRect();
        TextStyle s;
        s.family = L"Vaporwave Icons";
        s.size = 20;
        s.trim = false;
        s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        auto l = p.text().layout(m_fav ? L"\xE00B" : L"\xE00C", s, h.w, h.h);
        DWRITE_TEXT_METRICS tm{};
        l->GetMetrics(&tm);
        p.drawText(l.Get(), Point{h.x, h.y + (h.h - tm.height) / 2}, m_fav ? Pal().primary : Pal().textDim);
        if (m_ringStart > 0) {  // un-favouriting: a ring runs round the heart; click again to keep it
            float prog = (float)std::clamp((FrameTimeMs() - m_ringStart) / kRingMs, 0.0, 1.0);
            float cx = h.x + h.w / 2, cy = h.y + h.h / 2, rad = h.w / 2 - 1;
            float circ = 6.2831853f * rad, w = 2.0f;
            D2D1_STROKE_STYLE_PROPERTIES sp =
                D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                            D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
            float dashes[2] = {std::max(0.01f, circ * (1.0f - prog) / w), circ / w + 4};
            ComPtr<ID2D1StrokeStyle> st;
            ComPtr<ID2D1Factory> fac;
            p.dc()->GetFactory(&fac);
            ComPtr<ID2D1Factory1> fac1;
            fac.As(&fac1);
            if (fac1 && SUCCEEDED(fac1->CreateStrokeStyle(sp, dashes, 2, &st))) {
                p.strokeCircle(Point{cx, cy}, rad, w, st.Get(), Pal().primary, -90.0f);
            }
            invalidate();  // keep animating while it runs
        }
    }
}
void TrackRow::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    invalidate();
}
bool TrackRow::pointer(const PointerEvent& e) {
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
void TrackRow::setHeart(bool show, bool filled, double ringStartMs) {
    m_showHeart = show;
    m_fav = filled;
    m_ringStart = ringStartMs;
    invalidate();
}
void TrackRow::setCurrent(bool cur) {
    if (cur == m_current) return;
    m_current = cur;
    if (cur)
        m_title->setColor(Pal().primary);
    else
        m_title->resetColor();
    invalidate();
}
void TrackRow::setData(const ItemData& d, bool fav) {
    m_title->setTextNoLayout(d.title);
    m_sub->setTextNoLayout(d.subtitle);
    m_album->setTextNoLayout(d.extra);
    m_dur->setTextNoLayout(d.duration);
    m_fav = fav;
    a11y.name = d.title + L", " + d.subtitle;
    m_key = d.imageKey;
    uint64_t token = ++m_token;
    m_img->setBitmap(nullptr);
    m_img->noArt = m_key.empty();
    if (m_key.empty()) return;
    if (auto b = H()->images().peek(m_key)) {
        m_img->setBitmap(b);
        return;
    }
    std::weak_ptr<TrackRow> wk = std::static_pointer_cast<TrackRow>(shared_from_this());
    std::string key = m_key;
    H()->images().request(key, d.imageLoader, [wk, key, token]() {
        auto self = wk.lock();
        if (self && H() && token == self->m_token && key == self->m_key)
            self->m_img->setBitmap(H()->images().peek(key));
    });
}

}  // namespace cr
