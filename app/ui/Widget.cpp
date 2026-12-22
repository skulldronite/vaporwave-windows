// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Widget.h"

#include "util/I18n.h"

#include <algorithm>

namespace cr {

namespace {
Host*& CurrentHost() {
  static Host* host = nullptr;
  return host;
}
}  // namespace

Host* H() {
  return CurrentHost();
}
void SetHost(Host* h) {
  CurrentHost() = h;
}

// Widget
Widget::~Widget() {
  if (H() != nullptr) H()->forget(this);
}

void Widget::add(std::shared_ptr<Widget> c) {
  c->m_parent = this;
  m_kids.push_back(std::move(c));
  invalidateLayout();
}
void Widget::clearChildren() {
  for (auto const& k : m_kids)
    k->m_parent = nullptr;
  m_kids.clear();
  invalidateLayout();
}
void Widget::remove(Widget* c) {
  const auto it = std::ranges::find_if(m_kids, [c](const auto& child) { return child.get() == c; });
  if (it != m_kids.end()) {
    (*it)->m_parent = nullptr;
    m_kids.erase(it);
  }
  invalidateLayout();
}

Size Widget::measure(Size avail) {
  Size s{};
  for (auto const& k : m_kids)
    if (k->visible) {
      Size const c = k->desired(avail);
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
  for (auto const& k : m_kids)
    if (k->visible)
      k->arrange(Rect{.x = k->margin.l,
                      .y = k->margin.t,
                      .w = std::max(0.0f, r.w - k->margin.l - k->margin.r),
                      .h = std::max(0.0f, r.h - k->margin.t - k->margin.b)});
}

void Widget::paint(Painter& p) {
  paintChildren(p);
}
void Widget::paintChildren(Painter& p) const {
  for (auto const& k : m_kids) {
    if (!k->visible || k->occluded) continue;
    p.save();
    p.translate(k->m_bounds.x, k->m_bounds.y);
    k->paint(p);
    p.restore();
  }
}
void Widget::invalidate() {
  if (H() != nullptr) H()->requestFrame();
}
void Widget::invalidateLayout() {
  if (H() != nullptr) H()->requestLayout();
}

Widget* Widget::hitTest(Point local) {
  if (!visible || !localBounds().contains(local)) return nullptr;
  for (size_t i = m_kids.size(); i-- > 0;) {
    Widget* k = m_kids[i].get();
    if (!k->visible) continue;
    if (Widget* h = k->hitTest(Point{.x = local.x - k->m_bounds.x, .y = local.y - k->m_bounds.y}))
      return h;
  }
  return this;
}
Point Widget::toLocal(Point wp) const {
  for (const Widget* w = this; w != nullptr; w = w->m_parent) {
    wp.x -= w->m_bounds.x;
    wp.y -= w->m_bounds.y;
  }
  return wp;
}
Point CursorInWindow() {
  POINT cursor{};
  GetCursorPos(&cursor);
  ScreenToClient(H()->hwnd(), &cursor);
  float x = static_cast<float>(cursor.x);
  if (vw::CurrentLanguage().rtl) {
    RECT client{};
    GetClientRect(H()->hwnd(), &client);
    x = static_cast<float>(client.right) - x;
  }
  return Point{.x = x / H()->scale(), .y = static_cast<float>(cursor.y) / H()->scale()};
}

Point Widget::toWindow(Point lp) const {
  for (const Widget* w = this; w != nullptr; w = w->m_parent) {
    lp.x += w->m_bounds.x;
    lp.y += w->m_bounds.y;
  }
  return lp;
}

// Label
Label::Label(std::wstring text, TextStyle st, bool dim_)
    : style(st), dim(dim_), m_text(std::move(text)) {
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
  auto const m = H()->text().measure(m_text, style, avail.w > 0 ? avail.w : 10000);
  return Size{.w = std::ceil(m.widthIncludingTrailingWhitespace), .h = std::ceil(m.height)};
}
void Label::paint(Painter& p) {
  auto const l =
      p.text().layout(m_text, style, std::max(1.0f, m_bounds.w), std::max(1.0f, m_bounds.h));
  Color color = dim ? Pal().textDim : Pal().text;
  if (accent) color = Pal().primary;
  if (m_custom) color = m_color;
  p.drawText(l.Get(), Point{.x = 0, .y = 0}, color);
}

}  // namespace cr
