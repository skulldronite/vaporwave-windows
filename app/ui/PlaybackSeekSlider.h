// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "core/App.h"
#include "ui/Controls.h"
#include "ui/PlaybackMotion.h"

namespace cr {
class PlaybackSeekSlider : public Slider {
 public:
  PlaybackSeekSlider() { animateClicks = true; }
  void paint(Painter& painter) override {
    auto const& c = Ctl();
    if (m_track != c.trackSerial) {
      cancelClickAnimation();
      m_track = c.trackSerial;
    }
    bool const running = c.hasCur && c.audio.playing() && !c.audio.loading() && !c.audio.seeking();
    double const duration = c.hasCur ? c.audio.duration() : 0;
    double const position =
        m_clock.sample(c.hasCur ? c.audio.position() : 0, duration, c.audio.speed(), running,
                       c.trackSerial, c.audio.seekRevision(), FrameTimeMs());
    if (!dragging()) setValue(duration > 0 ? static_cast<float>(position / duration) : 0);
    Slider::paint(painter);
    if (running) invalidate();
  }

 private:
  PlaybackPosition m_clock;
  uint64_t m_track = 0;
};
}  // namespace cr
