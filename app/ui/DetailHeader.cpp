#include "ui/DetailHeader.h"

#include <algorithm>

namespace cr {
namespace {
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
        bool const wide = avail.w >= natural.w + 592;
        float const rows = m_kids[3]->desired(Size{.w = std::max(1.0f, avail.w - 96), .h = avail.h}).h;
        return Size{.w = avail.w, .h = wide ? 180.0f : 176 + rows + 8};
    }
    void arrange(Rect r) override {
        m_bounds = r;
        Size const natural = m_kids[3]->desired(Size{.w = 10000, .h = r.h});
        bool const wide = r.w >= natural.w + 592;
        float const room = std::max(1.0f, r.w - 96);
        Size const actions = m_kids[3]->desired(Size{.w = wide ? natural.w : room, .h = r.h});
        float const infoWidth = std::max(1.0f, r.w - 264 - (wide ? actions.w + 8 : 0));
        m_kids[0]->arrange(Rect{.x = 16, .y = 70, .w = 40, .h = 40});
        m_kids[1]->arrange(Rect{.x = 72, .y = 16, .w = 148, .h = 148});
        m_kids[2]->arrange(Rect{.x = 240, .y = 16, .w = infoWidth, .h = 148});
        m_kids[3]->arrange(Rect{.x = wide ? r.w - 24 - actions.w : 72,
                                .y = wide ? (180 - actions.h) / 2 : 176,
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
}  // namespace cr
