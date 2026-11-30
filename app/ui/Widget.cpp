#include "ui/Widget.h"

#include <algorithm>

namespace cr {

static Host* g_host = nullptr;
Host* H() {
    return g_host;
}
void SetHost(Host* h) {
    g_host = h;
}

// ------------------------------------------------------------------------------------------------ Painter
static D2D1_COLOR_F D(Color c) {
    return D2D1::ColorF(c.r, c.g, c.b, c.a);
}

void Painter::clear(Color c) {
    m_dc->Clear(D(c));
}
void Painter::fillRect(Rect r, Color c) {
    brush(c);
    m_dc->FillRectangle(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), m_brush.Get());
}
void Painter::fillRound(Rect r, float rad, Color c) {
    brush(c);
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), rad, rad), m_brush.Get());
}
void Painter::strokeRound(Rect r, float rad, float width, Color c) {
    brush(c);
    float h = width / 2;
    m_dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x + h, r.y + h, r.x + r.w - h, r.y + r.h - h), rad, rad),
                               m_brush.Get(), width);
}
void Painter::gradient(Rect r, float radius, const std::vector<GradientStop>& stops, Point from, Point to) {
    std::vector<D2D1_GRADIENT_STOP> gs;
    gs.reserve(stops.size());
    for (const GradientStop& s : stops) {
        gs.push_back(D2D1::GradientStop(s.position, D2D1::ColorF(s.color.r, s.color.g, s.color.b, s.color.a)));
    }
    ComPtr<ID2D1GradientStopCollection> coll;
    if (FAILED(m_dc->CreateGradientStopCollection(gs.data(), (UINT32)gs.size(), &coll))) return;
    ComPtr<ID2D1LinearGradientBrush> lb;
    if (FAILED(m_dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.x + from.x * r.w, r.y + from.y * r.h),
                                                D2D1::Point2F(r.x + to.x * r.w, r.y + to.y * r.h)),
            coll.Get(), &lb)))
        return;
    m_dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), radius, radius),
                               lb.Get());
}
void Painter::fillEllipse(Point c, float rx, float ry, Color col) {
    brush(col);
    m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c.x, c.y), rx, ry), m_brush.Get());
}
void Painter::drawText(IDWriteTextLayout* l, Point at, Color c) {
    if (!l) return;
    brush(c);
    m_dc->DrawTextLayout(D2D1::Point2F(at.x, at.y), l, m_brush.Get());
}
void Painter::bitmap(ID2D1Bitmap* b, Rect dst, float opacity) {
    if (!b) return;
    m_dc->DrawBitmap(b, D2D1::RectF(dst.x, dst.y, dst.x + dst.w, dst.y + dst.h), opacity,
                     D2D1_INTERPOLATION_MODE_LINEAR);
}
void Painter::strokeCircle(Point c, float radius, float width, ID2D1StrokeStyle* style, Color col, float startDeg) {
    brush(col);
    D2D1_MATRIX_3X2_F old;
    m_dc->GetTransform(&old);
    m_dc->SetTransform(D2D1::Matrix3x2F::Rotation(startDeg, D2D1::Point2F(c.x, c.y)) * old);
    m_dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(c.x, c.y), radius, radius), m_brush.Get(), width, style);
    m_dc->SetTransform(old);
}
void Painter::strokeGeometry(ID2D1Geometry* g, ID2D1StrokeStyle* style, float scale, float tx, float ty, float width,
                             Color c) {
    brush(c);
    D2D1_MATRIX_3X2_F old;
    m_dc->GetTransform(&old);
    m_dc->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale) * D2D1::Matrix3x2F::Translation(tx, ty) * old);
    m_dc->DrawGeometry(g, m_brush.Get(), width, style);
    m_dc->SetTransform(old);
}
void Painter::pushClip(Rect r) {
    m_dc->PushAxisAlignedClip(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), D2D1_ANTIALIAS_MODE_ALIASED);
}
void Painter::popClip() {
    m_dc->PopAxisAlignedClip();
}
void Painter::save() {
    D2D1_MATRIX_3X2_F m;
    m_dc->GetTransform(&m);
    m_stack.push_back(m);
}
void Painter::restore() {
    if (!m_stack.empty()) {
        m_dc->SetTransform(m_stack.back());
        m_stack.pop_back();
    }
}
void Painter::pushOpacity(float a) {
    m_dc->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                           D2D1::IdentityMatrix(), a),
                    nullptr);
}
void Painter::popOpacity() {
    m_dc->PopLayer();
}
void Painter::rotate(float deg, float cx, float cy) {
    D2D1_MATRIX_3X2_F m;
    m_dc->GetTransform(&m);
    m_dc->SetTransform(D2D1::Matrix3x2F::Rotation(deg, D2D1::Point2F(cx, cy)) * m);
}
void Painter::maskFill(ID2D1Bitmap* mask, Rect d, Color c) {
    if (!mask) return;
    brush(c);
    D2D1_RECT_F dst = D2D1::RectF(d.x, d.y, d.x + d.w, d.y + d.h);
    D2D1_ANTIALIAS_MODE old = m_dc->GetAntialiasMode();
    m_dc->SetAntialiasMode(
        D2D1_ANTIALIAS_MODE_ALIASED);  // FillOpacityMask fails (and poisons the frame) in any other mode
    m_dc->FillOpacityMask(mask, m_brush.Get(), &dst, nullptr);
    m_dc->SetAntialiasMode(old);
}
void Painter::scale(float sx, float sy, float cx, float cy) {
    D2D1_MATRIX_3X2_F m;
    m_dc->GetTransform(&m);
    m_dc->SetTransform(D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(cx, cy)) * m);
}
void Painter::fillPolygon(const std::vector<Point>& pts, Color c) {
    if (pts.size() < 3) return;
    ComPtr<ID2D1Factory> f;
    m_dc->GetFactory(&f);
    ComPtr<ID2D1PathGeometry> g;
    if (FAILED(f->CreatePathGeometry(&g))) return;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(g->Open(&sink))) return;
    sink->BeginFigure(D2D1::Point2F(pts[0].x, pts[0].y), D2D1_FIGURE_BEGIN_FILLED);
    for (size_t i = 1; i < pts.size(); ++i)
        sink->AddLine(D2D1::Point2F(pts[i].x, pts[i].y));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    brush(c);
    m_dc->FillGeometry(g.Get(), m_brush.Get());
}
void Painter::translate(float x, float y) {
    D2D1_MATRIX_3X2_F m;
    m_dc->GetTransform(&m);
    m_dc->SetTransform(D2D1::Matrix3x2F::Translation(x, y) * m);
}

// ------------------------------------------------------------------------------------------------ Widget
Widget::~Widget() {
    if (g_host) g_host->forget(this);
}

void Widget::add(std::shared_ptr<Widget> c) {
    c->m_parent = this;
    m_kids.push_back(std::move(c));
    invalidateLayout();
}
void Widget::clearChildren() {
    for (auto& k : m_kids)
        k->m_parent = nullptr;
    m_kids.clear();
    invalidateLayout();
}
void Widget::remove(Widget* c) {
    for (size_t i = 0; i < m_kids.size(); ++i)
        if (m_kids[i].get() == c) {
            m_kids[i]->m_parent = nullptr;
            m_kids.erase(m_kids.begin() + i);
            break;
        }
    invalidateLayout();
}

Size Widget::measure(Size avail) {
    Size s{};
    for (auto& k : m_kids)
        if (k->visible) {
            Size c = k->desired(avail);
            s.w = std::max(s.w, c.w + k->margin.l + k->margin.r);
            s.h = std::max(s.h, c.h + k->margin.t + k->margin.b);
        }
    return s;
}
Size Widget::desired(Size avail) {
    if (maxWidth >= 0) avail.w = std::min(avail.w, maxWidth);
    Size s = measure(avail);
    if (maxWidth >= 0) s.w = std::min(s.w, maxWidth);
    if (width >= 0) s.w = width;
    if (height >= 0) s.h = height;
    return s;
}
void Widget::arrange(Rect r) {
    m_bounds = r;
    for (auto& k : m_kids)
        if (k->visible)
            k->arrange(Rect{k->margin.l, k->margin.t, std::max(0.0f, r.w - k->margin.l - k->margin.r),
                            std::max(0.0f, r.h - k->margin.t - k->margin.b)});
}

void Widget::paint(Painter& p) {
    paintChildren(p);
}
void Widget::paintChildren(Painter& p) {
    for (auto& k : m_kids) {
        if (!k->visible) continue;
        p.save();
        p.translate(k->m_bounds.x, k->m_bounds.y);
        k->paint(p);
        p.restore();
    }
}
void Widget::invalidate() {
    if (g_host) g_host->requestFrame();
}
void Widget::invalidateLayout() {
    if (g_host) g_host->requestLayout();
}

Widget* Widget::hitTest(Point local) {
    if (!visible || !localBounds().contains(local)) return nullptr;
    for (size_t i = m_kids.size(); i-- > 0;) {
        Widget* k = m_kids[i].get();
        if (!k->visible) continue;
        if (Widget* h = k->hitTest(Point{local.x - k->m_bounds.x, local.y - k->m_bounds.y})) return h;
    }
    return this;
}
Point Widget::toLocal(Point wp) const {
    for (const Widget* w = this; w; w = w->m_parent) {
        wp.x -= w->m_bounds.x;
        wp.y -= w->m_bounds.y;
    }
    return wp;
}
Point Widget::toWindow(Point lp) const {
    for (const Widget* w = this; w; w = w->m_parent) {
        lp.x += w->m_bounds.x;
        lp.y += w->m_bounds.y;
    }
    return lp;
}

// ------------------------------------------------------------------------------------------------ Label
Label::Label(std::wstring text, TextStyle st, bool dim_) : style(st), dim(dim_), m_text(std::move(text)) {
    a11y.role = Role::Text;
    a11y.name = m_text;
}
void Label::setText(std::wstring t) {
    if (t == m_text) return;
    m_text = std::move(t);
    a11y.name = m_text;
    invalidateLayout();
}
void Label::setTextNoLayout(std::wstring t) {
    if (t == m_text) return;
    m_text = std::move(t);
    a11y.name = m_text;
    invalidate();
}
Size Label::measure(Size avail) {
    auto m = H()->text().measure(m_text, style, avail.w > 0 ? avail.w : 10000);
    return Size{std::ceil(m.widthIncludingTrailingWhitespace), std::ceil(m.height)};
}
void Label::paint(Painter& p) {
    auto l = p.text().layout(m_text, style, std::max(1.0f, m_bounds.w), std::max(1.0f, m_bounds.h));
    p.drawText(l.Get(), Point{0, 0}, m_custom ? m_color : accent ? Pal().primary : (dim ? Pal().textDim : Pal().text));
}

// ------------------------------------------------------------------------------------------------ Stack
Size Stack::measure(Size avail) {
    float main = 0, crossMax = 0;
    int n = 0;
    Size inner{std::max(0.0f, avail.w - padding.l - padding.r), std::max(0.0f, avail.h - padding.t - padding.b)};
    for (auto& k : m_kids) {
        if (!k->visible) continue;
        Size c = k->desired(inner);
        float cm = (vertical ? c.h + k->margin.t + k->margin.b : c.w + k->margin.l + k->margin.r);
        float cc = (vertical ? c.w + k->margin.l + k->margin.r : c.h + k->margin.t + k->margin.b);
        main += cm;
        crossMax = std::max(crossMax, cc);
        ++n;
    }
    if (n > 1) main += spacing * (n - 1);
    Size s = vertical ? Size{crossMax, main} : Size{main, crossMax};
    s.w += padding.l + padding.r;
    s.h += padding.t + padding.b;
    return s;
}
void Stack::arrange(Rect r) {
    m_bounds = r;
    float W = r.w - padding.l - padding.r, Hh = r.h - padding.t - padding.b;
    float mainAvail = vertical ? Hh : W, crossAvail = vertical ? W : Hh;
    float used = 0, flexSum = 0;
    int n = 0;
    std::vector<Size> d;
    for (auto& k : m_kids) {
        if (!k->visible) {
            d.push_back({});
            continue;
        }
        Size c = k->desired(Size{std::max(0.0f, W), std::max(0.0f, Hh)});
        if (k->flex > 0) {
            if (vertical)
                c.h = 0;
            else
                c.w = 0;
        }  // flexible children start from nothing and share what is left
        d.push_back(c);
        used += (vertical ? c.h + k->margin.t + k->margin.b : c.w + k->margin.l + k->margin.r);
        flexSum += k->flex;
        ++n;
    }
    if (n > 1) used += spacing * (n - 1);
    float left = std::max(0.0f, mainAvail - used);
    float pos = vertical ? padding.t : padding.l;
    if (flexSum <= 0 && centerMain) pos += left / 2;
    for (size_t i = 0; i < m_kids.size(); ++i) {
        Widget* k = m_kids[i].get();
        if (!k->visible) continue;
        float extra = flexSum > 0 ? left * k->flex / flexSum : 0;
        float cm = (vertical ? d[i].h : d[i].w) + extra;
        float mLead = vertical ? k->margin.t : k->margin.l, mTrail = vertical ? k->margin.b : k->margin.r;
        float cLead = vertical ? k->margin.l : k->margin.t, cTrail = vertical ? k->margin.r : k->margin.b;
        float cc = vertical ? d[i].w : d[i].h;
        float crossStart = vertical ? padding.l : padding.t;
        float crossPos = crossStart + cLead, crossSize = cc;
        float room = crossAvail - cLead - cTrail;
        switch (this->cross) {
        case Align::Stretch:
            crossSize = (vertical && k->maxWidth >= 0) ? std::min(room, k->maxWidth) : room;
            break;
        case Align::Center:
            crossPos = crossStart + cLead + (room - cc) / 2;
            break;
        case Align::End:
            crossPos = crossStart + crossAvail - cTrail - cc;
            break;
        default:
            break;
        }
        pos += mLead;
        if (vertical)
            k->arrange(Rect{crossPos, pos, crossSize, cm});
        else
            k->arrange(Rect{pos, crossPos, cm, crossSize});
        pos += cm + mTrail + spacing;
    }
}
void Stack::paint(Painter& p) {
    if (fill) p.fillRect(localBounds(), Pal().surface);
    paintChildren(p);
}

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
Size Button::measure(Size) {
    auto m = H()->text().measure(m_label, style);
    return Size{std::ceil(m.widthIncludingTrailingWhitespace) + 36 + (m_dice ? 29.0f : 0.0f), 40};
}
void Button::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect r = localBounds();
    float rad = r.h / 2;
    float hv = m_hover.value(), pr = m_press.value();
    if (filled) {
        p.fillRound(r, rad, pal.primary);
        p.fillRound(r, rad, WithAlpha(pal.onPrimary, 0.10f * hv + 0.12f * pr));
    } else {
        p.fillRound(r, rad,
                    WithAlpha(pal.dark ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1}, 0.07f + 0.07f * hv + 0.08f * pr));
    }
    if (m_kbFocus) p.strokeRound(Rect{r.x - 3, r.y - 3, r.w + 6, r.h + 6}, rad + 3, 2, pal.primary);
    TextStyle s = style;
    s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    auto l = p.text().layout(m_label, s, r.w - (m_dice ? 29.0f : 0.0f));
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    Color ink = filled ? pal.onPrimary : pal.text;
    p.drawText(l.Get(), Point{m_dice ? 29.0f : 0.0f, (r.h - tm.height) / 2}, ink);
    if (m_dice) {
        // a die: rounded square with up to 6 pips; while rolling it turns a full circle in six quick steps with a new
        // face each step
        double el = m_rolling ? NowMs() - m_rollT0 : 0;
        int step = std::min(6, (int)(el / 90.0));
        float angle = m_rolling ? (float)std::min(360.0, el / 90.0 * 60.0) : 0.0f;
        static int shown = 5;
        (void)shown;
        float cx = 18 + 10 + 0.0f, cy = r.h / 2;
        auto textW = std::ceil(tm.widthIncludingTrailingWhitespace);
        cx = (r.w - (textW + 29.0f)) / 2 + 10;
        p.save();
        p.rotate(angle, cx, cy);
        // a solid die with the pips cut out of it (they show the button colour)
        Color hole = filled ? pal.primary : Mix(pal.high, pal.highest, 0.0f);
        p.fillRound(Rect{cx - 10, cy - 10, 20, 20}, 5.5f, ink);
        static const int pat[7][6] = {
            {-1}, {4, -1}, {0, 8, -1}, {0, 4, 8, -1}, {0, 2, 6, 8, -1}, {0, 2, 4, 6, 8, -1}, {0, 2, 3, 5, 6, 8}};
        for (int k = 0; k < 6 && pat[m_dieValue][k] >= 0; ++k) {
            int i = pat[m_dieValue][k];
            p.fillEllipse(Point{cx - 10 + 4.4f + 5.6f * (i % 3), cy - 10 + 4.4f + 5.6f * (i / 3)}, 1.9f, 1.9f, hole);
        }
        p.restore();
        if (m_rolling) {
            static int lastStep = -1;
            if (step != lastStep) {
                lastStep = step;
                if (step < 6) {
                    int v;
                    do {
                        v = 1 + std::rand() % 6;
                    } while (v == m_dieValue);
                    const_cast<Button*>(this)->m_dieValue = v;
                }
            }
            if (step >= 6) {
                const_cast<Button*>(this)->m_rolling = false;
                lastStep = -1;
                auto fn = onClick;
                H()->defer([fn] {
                    if (fn) fn();
                });
            } else
                invalidate();
        }
    }
}
void Button::hover(bool on) {
    m_isHover = on;
    m_hover.animateTo(on ? 1.0f : 0.0f, 120);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}
bool Button::pointer(const PointerEvent& e) {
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
    m_kbFocus = f && H()->focusVisible();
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
