#include "ui/DetailHeader.h"

#include "ui/Icons.h"

#include <algorithm>

namespace cr {
namespace {
class ArtistLink : public Button {
public:
    ArtistLink() : Button(L"", nullptr) { style.size = 13; }
    void setName(const std::wstring& name) {
        m_name = name;
        setLabel(L"\u2003 " + name);
    }
    void paint(Painter& painter) override {
        TextStyle glyph;
        glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
        glyph.size = 14;
        painter.drawText(painter.text().layout(icon::Artist, glyph, 20).Get(), Point{.x = 4, .y = 5}, Pal().primary);
        painter.drawText(painter.text().layout(m_name, style, std::max(1.0f, m_bounds.w - 28)).Get(),
                         Point{.x = 26, .y = 4}, Pal().primary);
        if (H()->focus() == this && H()->focusVisible()) painter.strokeRound(localBounds(), 6, 2, Pal().primary);
    }

private:
    std::wstring m_name;
};
class DetailActions : public Widget {
public:
    Size measure(Size avail) override { return layout(avail.w, false); }
    void arrange(Rect r) override {
        m_bounds = r;
        layout(r.w, true);
    }

private:
    Size layout(float availableWidth, bool arrange) {
        float const room = std::max(1.0f, availableWidth);
        float x = 0, y = 0, rowHeight = 0, usedWidth = 0;
        for (auto const& child : m_kids) {
            if (!child->visible) continue;
            Size const size = child->desired(Size{.w = room, .h = 100});
            if (x > 0 && x + size.w > room) {
                y += rowHeight + 8;
                x = 0;
                rowHeight = 0;
            }
            float const childWidth = std::min(room, size.w);
            if (arrange) child->arrange(Rect{.x = x, .y = y, .w = childWidth, .h = size.h});
            usedWidth = std::max(usedWidth, x + childWidth);
            x += childWidth + 8;
            rowHeight = std::max(rowHeight, size.h);
        }
        return Size{.w = usedWidth, .h = y + rowHeight};
    }
};

class DetailHeader : public Widget {
public:
    Size measure(Size avail) override {
        Size const natural = m_kids[3]->desired(Size{.w = 10000, .h = avail.h});
        bool const wide = avail.w >= natural.w + 654;
        float const rows = m_kids[3]->desired(Size{.w = std::max(1.0f, avail.w - 96), .h = avail.h}).h;
        float const infoWidth = std::max(1.0f, avail.w - 326 - (wide ? natural.w + 8 : 0));
        float const top = std::max(242.0f, m_kids[2]->desired(Size{.w = infoWidth, .h = avail.h}).h + 32);
        return Size{.w = avail.w, .h = wide ? top : top + rows + 8};
    }
    void arrange(Rect r) override {
        m_bounds = r;
        Size const natural = m_kids[3]->desired(Size{.w = 10000, .h = r.h});
        bool const wide = r.w >= natural.w + 654;
        float const room = std::max(1.0f, r.w - 96);
        Size const actions = m_kids[3]->desired(Size{.w = wide ? natural.w : room, .h = r.h});
        float const infoWidth = std::max(1.0f, r.w - 326 - (wide ? actions.w + 8 : 0));
        float const infoHeight = m_kids[2]->desired(Size{.w = infoWidth, .h = r.h}).h;
        float const top = std::max(242.0f, infoHeight + 32);
        m_kids[0]->arrange(Rect{.x = 16, .y = (top - 40) / 2, .w = 40, .h = 40});
        m_kids[1]->arrange(Rect{.x = 72, .y = 16, .w = 210, .h = 210});
        m_kids[2]->arrange(Rect{.x = 302, .y = 16, .w = infoWidth, .h = top - 32});
        m_kids[3]->arrange(Rect{.x = wide ? r.w - 24 - actions.w : 72,
                                .y = wide ? (top - actions.h) / 2 : top,
                                .w = wide ? actions.w : room,
                                .h = actions.h});
    }
};
}  // namespace

std::shared_ptr<Widget> MakeDetailHeader() {
    return std::make_shared<DetailHeader>();
}
std::shared_ptr<Widget> MakeDetailActions() {
    return std::make_shared<DetailActions>();
}
std::shared_ptr<Button> MakeArtistLink() {
    return std::make_shared<ArtistLink>();
}
void SetArtistLinkText(Button& link, const std::wstring& name) {
    dynamic_cast<ArtistLink&>(link).setName(name);
}
}  // namespace cr
