// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TrackSections.h"

#include <algorithm>
#include <utility>

namespace cr {
namespace {
class StickySections : public Widget, public ViewportAware {
 public:
  StickySections(std::shared_ptr<Widget> hero, std::shared_ptr<Widget> toolbar,
                 std::shared_ptr<Widget> body)
      : m_hero(std::move(hero)), m_toolbar(std::move(toolbar)), m_body(std::move(body)) {
    add(m_hero);
    add(m_body);
    add(m_toolbar);  // Drawn and hit-tested above the rows it covers.
  }
  Size measure(Size avail) override {
    m_headH = m_hero->visible ? m_hero->desired(avail).h : 0;
    m_barH = m_toolbar->visible ? m_toolbar->desired(avail).h : 0;
    m_bodyH = m_body->visible ? m_body->desired(avail).h : 0;
    return Size{.w = avail.w, .h = m_headH + m_barH + m_bodyH};
  }
  void arrange(Rect r) override {
    m_bounds = r;
    m_hero->arrange(Rect{.w = r.w, .h = m_headH});
    m_body->arrange(Rect{.y = m_headH + m_barH, .w = r.w, .h = m_bodyH});
    m_toolbar->arrange(Rect{.y = m_headH, .w = r.w, .h = m_barH});
    setViewport(m_top, m_viewH);
  }
  void setViewport(float top, float viewHeight) override {
    m_top = top;
    m_viewH = viewHeight;
    m_toolbar->setPosition(0, std::max(m_headH, top));
    if (auto* aware = dynamic_cast<ViewportAware*>(m_hero.get()))
      aware->setViewport(top, viewHeight);
    if (auto* aware = dynamic_cast<ViewportAware*>(m_body.get()))
      aware->setViewport(top - m_headH - m_barH, viewHeight);
  }

 private:
  std::shared_ptr<Widget> m_hero, m_toolbar, m_body;
  float m_headH = 0, m_barH = 0, m_bodyH = 0, m_top = 0, m_viewH = 0;
};
}  // namespace
std::shared_ptr<Widget> MakeStickyTrackSections(std::shared_ptr<Widget> hero,
                                                std::shared_ptr<Widget> toolbar,
                                                std::shared_ptr<Widget> body) {
  return std::make_shared<StickySections>(std::move(hero), std::move(toolbar), std::move(body));
}
}  // namespace cr
