#include "ui/Widget.h"

#include <algorithm>

namespace cr {

// ------------------------------------------------------------------------------------------------ Stack
Size Stack::measure(Size avail) {
    float main = 0, crossMax = 0;
    int n = 0;
    Size const inner{.w = std::max(0.0f, avail.w - padding.l - padding.r),
                     .h = std::max(0.0f, avail.h - padding.t - padding.b)};
    for (auto const& k : m_kids) {
        if (!k->visible) continue;
        Size const c = k->desired(inner);
        float const cm = (vertical ? c.h + k->margin.t + k->margin.b : c.w + k->margin.l + k->margin.r);
        float const cc = (vertical ? c.w + k->margin.l + k->margin.r : c.h + k->margin.t + k->margin.b);
        main += cm;
        crossMax = std::max(crossMax, cc);
        ++n;
    }
    if (n > 1) main += spacing * static_cast<float>(n - 1);
    Size s = vertical ? Size{.w = crossMax, .h = main} : Size{.w = main, .h = crossMax};
    s.w += padding.l + padding.r;
    s.h += padding.t + padding.b;
    return s;
}
void Stack::arrange(Rect r) {
    m_bounds = r;
    const float W = r.w - padding.l - padding.r, Hh = r.h - padding.t - padding.b;
    const float mainAvail = vertical ? Hh : W, crossAvail = vertical ? W : Hh;
    float used = 0, flexSum = 0;
    int n = 0;
    std::vector<Size> d;
    for (auto const& k : m_kids) {
        if (!k->visible) {
            d.push_back({});
            continue;
        }
        Size c = k->desired(Size{.w = std::max(0.0f, W), .h = std::max(0.0f, Hh)});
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
    if (n > 1) used += spacing * static_cast<float>(n - 1);
    float const left = std::max(0.0f, mainAvail - used);
    float pos = vertical ? padding.t : padding.l;
    if (flexSum <= 0 && centerMain) pos += left / 2;
    for (size_t i = 0; i < m_kids.size(); ++i) {
        Widget* k = m_kids[i].get();
        if (!k->visible) continue;
        float const extra = flexSum > 0 ? left * k->flex / flexSum : 0;
        float const cm = (vertical ? d[i].h : d[i].w) + extra;
        const float mLead = vertical ? k->margin.t : k->margin.l, mTrail = vertical ? k->margin.b : k->margin.r;
        const float cLead = vertical ? k->margin.l : k->margin.t, cTrail = vertical ? k->margin.r : k->margin.b;
        float const cc = vertical ? d[i].w : d[i].h;
        float const crossStart = vertical ? padding.l : padding.t;
        float crossPos = crossStart + cLead, crossSize = cc;
        float const room = crossAvail - cLead - cTrail;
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
            k->arrange(Rect{.x = crossPos, .y = pos, .w = crossSize, .h = cm});
        else
            k->arrange(Rect{.x = pos, .y = crossPos, .w = cm, .h = crossSize});
        pos += cm + mTrail + spacing;
    }
}
void Stack::paint(Painter& p) {
    if (fill) p.fillRect(localBounds(), Pal().surface);
    paintChildren(p);
}

}  // namespace cr
