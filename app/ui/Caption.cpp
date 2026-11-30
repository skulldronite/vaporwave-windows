#include "ui/Caption.h"

#include <algorithm>

namespace cr {

static const wchar_t* IconFont(TextEngine& t) {
    return t.hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
}

CaptionButton::CaptionButton(Kind k) : m_kind(k) {
    width = 46;
    a11y.role = Role::Button;
    a11y.name = k == Minimize ? L"Minimize" : k == Maximize ? L"Maximize" : L"Close";
}

void CaptionButton::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect r = localBounds();
    float hv = m_hover.value();
    bool close = m_kind == Close;
    if (close) {
        Color red = Rgb(0xC42B1C);
        p.fillRect(r, WithAlpha(red, hv * (m_pressed ? 0.8f : 1.0f)));
    } else {
        p.fillRect(r, WithAlpha(pal.dark ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1}, hv * (m_pressed ? 0.12f : 0.08f)));
    }
    const wchar_t* glyph = m_kind == Minimize   ? L"\xE921"
                           : m_kind == Maximize ? (H()->maximized() ? L"\xE923" : L"\xE922")
                                                : L"\xE8BB";
    TextStyle s;
    s.family = IconFont(H()->text());
    s.size = 10;
    s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    s.trim = false;
    auto l = p.text().layout(glyph, s, r.w, r.h);
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    Color fg = (close && hv > 0.5f) ? Color{1, 1, 1, 1} : pal.text;
    p.drawText(l.Get(), Point{0, (r.h - tm.height) / 2}, fg);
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
    return m_kind == Minimize ? 8 /*HTMINBUTTON*/ : m_kind == Maximize ? 9 /*HTMAXBUTTON*/ : 20 /*HTCLOSE*/;
}
void CaptionButton::press(bool down) {
    m_pressed = down;
    invalidate();
}
void CaptionButton::activate() {
    m_pressed = false;
    invalidate();
    H()->sysCommand(m_kind == Minimize   ? SC_MINIMIZE
                    : m_kind == Maximize ? (H()->maximized() ? SC_RESTORE : SC_MAXIMIZE)
                                         : SC_CLOSE);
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
    return Size{avail.w, kHeight};
}
void CaptionBar::arrange(Rect r) {
    m_bounds = r;
    float x = r.w;
    for (auto* b : {m_close.get(), m_max.get(), m_min.get()}) {
        x -= b->width;
        b->arrange(Rect{x, 0, b->width, r.h});
    }
    if (m_center) {
        float w = std::clamp(r.w - 2 * 170.0f, 160.0f, 560.0f);
        float h = 30;
        m_center->width = w;
        m_center->height = h;
        m_center->arrange(Rect{(r.w - w) / 2, (r.h - h) / 2, w, h});
    }
}
void CaptionBar::paint(Painter& p) {
    p.fillRect(localBounds(), Pal().bg);
    TextStyle s;
    s.size = 12;
    auto l = p.text().layout(m_title, s, std::max(10.0f, m_bounds.w - 160));
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    p.drawText(l.Get(), Point{14, (m_bounds.h - tm.height) / 2}, Pal().textDim);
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
