#include "ui/Caption.h"

#include <algorithm>

namespace cr {

namespace {
const wchar_t* IconFont(TextEngine& t) {
    return t.hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
}

}  // namespace

CaptionButton::CaptionButton(Kind k) : m_kind(k) {
    width = 46;
    a11y.role = Role::Button;
    switch (k) {
    case Minimize:
        a11y.name = L"Minimize";
        break;
    case Maximize:
        a11y.name = L"Maximize";
        break;
    case Close:
        a11y.name = L"Close";
        break;
    }
}

void CaptionButton::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect const r = localBounds();
    float const hv = m_hover.value();
    bool const close = m_kind == Close;
    if (close) {
        Color const red = Rgb(0xC42B1C);
        p.fillRect(r, WithAlpha(red, hv * (m_pressed ? 0.8f : 1.0f)));
    } else {
        p.fillRect(r,
                   WithAlpha(pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1},
                             hv * (m_pressed ? 0.12f : 0.08f)));
    }
    const wchar_t* glyph = L"\xE8BB";
    if (m_kind == Minimize)
        glyph = L"\xE921";
    else if (m_kind == Maximize)
        glyph = H()->maximized() ? L"\xE923" : L"\xE922";
    TextStyle s;
    s.family = IconFont(H()->text());
    s.size = 10;
    s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    s.trim = false;
    auto const l = p.text().layout(glyph, s, r.w, r.h);
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    Color const fg = (close && hv > 0.5f) ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : pal.text;
    p.drawText(l.Get(), Point{.x = 0, .y = (r.h - tm.height) / 2}, fg);
}

void CaptionButton::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, on ? 90.0f : 140.0f);
    if (!on) m_pressed = false;
    invalidate();
}
bool CaptionButton::pointer(const PointerEvent&) {
    return false;
}  // the window routes caption-button clicks as non-client messages
int CaptionButton::ncHit(Point) {
    switch (m_kind) {
    case Minimize:
        return HTMINBUTTON;
    case Maximize:
        return HTMAXBUTTON;
    case Close:
        return HTCLOSE;
    }
    return HTNOWHERE;
}
void CaptionButton::press(bool down) {
    m_pressed = down;
    invalidate();
}
void CaptionButton::activate() {
    m_pressed = false;
    invalidate();
    switch (m_kind) {
    case Minimize:
        H()->sysCommand(SC_MINIMIZE);
        break;
    case Maximize:
        H()->sysCommand(H()->maximized() ? SC_RESTORE : SC_MAXIMIZE);
        break;
    case Close:
        H()->sysCommand(SC_CLOSE);
        break;
    }
}

CaptionBar::CaptionBar(std::wstring title) : m_title(std::move(title)) {
    height = kHeight;
    a11y.role = Role::Pane;
    a11y.name = L"Title bar";
    m_min = std::make_shared<CaptionButton>(CaptionButton::Minimize);
    m_max = std::make_shared<CaptionButton>(CaptionButton::Maximize);
    m_close = std::make_shared<CaptionButton>(CaptionButton::Close);
    add(m_min);
    add(m_max);
    add(m_close);
}
Size CaptionBar::measure(Size avail) {
    return Size{.w = avail.w, .h = kHeight};
}
void CaptionBar::arrange(Rect r) {
    m_bounds = r;
    float x = r.w;
    for (auto* b : {m_close.get(), m_max.get(), m_min.get()}) {
        x -= b->width;
        b->arrange(Rect{.x = x, .y = 0, .w = b->width, .h = r.h});
    }
    if (m_back) m_back->arrange(Rect{.x = 12, .y = 3, .w = 30, .h = 30});
    if (m_center) {
        float const w = std::clamp(r.w - 2 * 170.0f, 160.0f, 560.0f);
        float const h = 30;
        m_center->width = w;
        m_center->height = h;
        m_center->arrange(Rect{.x = (r.w - w) / 2, .y = (r.h - h) / 2, .w = w, .h = h});
    }
}
void CaptionBar::paint(Painter& p) {
    p.fillRect(localBounds(), Pal().bg);
    TextStyle s;
    s.size = 12;
    auto const l = p.text().layout(m_title, s, std::max(10.0f, m_bounds.w - 160));
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    p.drawText(l.Get(), Point{.x = 14, .y = (m_bounds.h - tm.height) / 2}, Pal().textDim);
    paintChildren(p);
}
int CaptionBar::ncHit(Point) {
    return 2 /*HTCAPTION*/;
}
void CaptionBar::setTitle(std::wstring t) {
    m_title = std::move(t);
    invalidate();
}

}  // namespace cr
