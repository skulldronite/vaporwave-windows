// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TrackSections.h"

#include <utility>

namespace cr {
namespace {
class TrackSections : public Widget, public ViewportAware {
 public:
  TrackSections(std::shared_ptr<Widget> leading, std::shared_ptr<Widget> tracks)
      : m_leading(std::move(leading)), m_tracks(std::move(tracks)) {
    add(m_leading);
    add(m_tracks);
  }
  Size measure(Size avail) override {
    m_leadingHeight = m_leading->visible ? m_leading->desired(avail).h : 0;
    m_trackHeight = m_tracks->visible ? m_tracks->desired(avail).h : 0;
    return Size{.w = avail.w, .h = m_leadingHeight + m_trackHeight};
  }
  void arrange(Rect r) override {
    m_bounds = r;
    if (m_leading->visible) m_leading->arrange(Rect{.w = r.w, .h = m_leadingHeight});
    if (m_tracks->visible)
      m_tracks->arrange(Rect{.y = m_leadingHeight, .w = r.w, .h = m_trackHeight});
    setViewport(m_top, m_viewHeight);
  }
  void setViewport(float top, float viewHeight) override {
    m_top = top;
    m_viewHeight = viewHeight;
    if (auto* aware = dynamic_cast<ViewportAware*>(m_leading.get()))
      aware->setViewport(top, viewHeight);
    if (auto* aware = dynamic_cast<ViewportAware*>(m_tracks.get()))
      aware->setViewport(top - m_leadingHeight, viewHeight);
  }

 private:
  std::shared_ptr<Widget> m_leading;
  std::shared_ptr<Widget> m_tracks;
  float m_leadingHeight = 0, m_trackHeight = 0, m_top = 0, m_viewHeight = 0;
};
}  // namespace

std::shared_ptr<Widget> MakeTrackSections(std::shared_ptr<Widget> leading,
                                          std::shared_ptr<Widget> tracks) {
  return std::make_shared<TrackSections>(std::move(leading), std::move(tracks));
}
}  // namespace cr
