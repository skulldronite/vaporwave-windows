// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Widget.h"

#include <algorithm>

namespace cr {

// Stack
Size Stack::measure(Size avail) {
  float main = 0, crossMax = 0;
  float presence = 0;
  Size const inner{.w = std::max(0.0f, avail.w - padding.l - padding.r),
                   .h = std::max(0.0f, avail.h - padding.t - padding.b)};
  // In a row the flexible children share what the fixed ones leave over. They are measured at that
  // width, so text in them wraps as it will when drawn and the row is as tall as the text.
  std::vector<Size> fixed(m_kids.size());
  float flexSum = 0, fixedMain = 0;
  if (!vertical) {
    float fixedPresence = 0;
    for (size_t i = 0; i < m_kids.size(); ++i) {
      Widget& k = *m_kids[i];
      if (!k.visible) continue;
      fixedMain +=
          spacing * std::min(1.0f, fixedPresence) * k.layoutPresence() + k.margin.l + k.margin.r;
      fixedPresence += k.layoutPresence();
      if (k.flex > 0) {
        flexSum += k.flex;
        continue;
      }
      fixed[i] = k.desired(inner);
      fixedMain += fixed[i].w;
    }
  }
  float const left = std::max(0.0f, inner.w - fixedMain);
  for (size_t i = 0; i < m_kids.size(); ++i) {
    auto const& k = m_kids[i];
    if (!k->visible) continue;
    main += spacing * std::min(1.0f, presence) * k->layoutPresence();
    Size c = fixed[i];
    if (vertical)
      c = k->desired(inner);
    else if (k->flex > 0)
      c = k->desired(Size{.w = std::max(0.0f, left * k->flex / flexSum - k->margin.l - k->margin.r),
                          .h = inner.h});
    float const cm = (vertical ? c.h + k->margin.t + k->margin.b : c.w + k->margin.l + k->margin.r);
    float const cc = (vertical ? c.w + k->margin.l + k->margin.r : c.h + k->margin.t + k->margin.b);
    main += cm;
    crossMax = std::max(crossMax, cc);
    presence += k->layoutPresence();
  }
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
  float presence = 0;
  std::vector<Size> d;
  for (auto const& k : m_kids) {
    if (!k->visible) {
      d.push_back({});
      continue;
    }
    // a row's flexible children are measured below, once the width they get is known
    Size c = (!vertical && k->flex > 0)
                 ? Size{}
                 : k->desired(Size{.w = std::max(0.0f, W), .h = std::max(0.0f, Hh)});
    used += spacing * std::min(1.0f, presence) * k->layoutPresence();
    if (k->flex > 0) {
      if (vertical)
        c.h = 0;
      else
        c.w = 0;
    }  // flexible children start from nothing and share what is left
    d.push_back(c);
    used += (vertical ? c.h + k->margin.t + k->margin.b : c.w + k->margin.l + k->margin.r);
    flexSum += k->flex;
    presence += k->layoutPresence();
  }
  float const left = std::max(0.0f, mainAvail - used);
  float pos = vertical ? padding.t : padding.l;
  if (flexSum <= 0 && centerMain) pos += left / 2;
  presence = 0;
  for (size_t i = 0; i < m_kids.size(); ++i) {
    Widget* k = m_kids[i].get();
    if (!k->visible) continue;
    pos += spacing * std::min(1.0f, presence) * k->layoutPresence();
    presence += k->layoutPresence();
    float const extra = flexSum > 0 ? left * k->flex / flexSum : 0;
    float const cm = (vertical ? d[i].h : d[i].w) + extra;
    if (!vertical && k->flex > 0)  // as tall as its content is at the width it really gets
      d[i].h = k->desired(Size{.w = std::max(0.0f, cm - k->margin.l - k->margin.r),
                               .h = std::max(0.0f, Hh)})
                   .h;
    const float mLead = vertical ? k->margin.t : k->margin.l,
                mTrail = vertical ? k->margin.b : k->margin.r;
    const float cLead = vertical ? k->margin.l : k->margin.t,
                cTrail = vertical ? k->margin.r : k->margin.b;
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
    pos += cm + mTrail;
  }
}
void Stack::paint(Painter& p) {
  if (fill) p.fillRect(localBounds(), Pal().surface);
  paintChildren(p);
}

}  // namespace cr
