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
    bool const changed = m_track != c.trackSerial;
    if (changed) {
      cancelClickAnimation();
      m_track = c.trackSerial;
    }
    bool const running = c.hasCur && c.audio.playing() && !c.audio.loading() && !c.audio.seeking();
    double const duration = c.hasCur ? c.audio.duration() : 0;
    double const position =
        m_clock.sample(c.hasCur ? c.audio.position() : 0, duration, c.audio.speed(), running,
                       c.trackSerial, c.audio.seekRevision(), FrameTimeMs());
    if (!dragging()) {
      setValue(duration > 0 ? static_cast<float>(position / duration) : 0);
      // A new song: slide back from where the bar was last drawn instead of jumping.
      if (changed && m_painted) glideFrom(m_shown, kTrackGlideMs);
    }
    Slider::paint(painter);
    m_shown = displayedValue();
    m_painted = true;
    if (running) invalidate();
  }

 private:
  static constexpr float kTrackGlideMs = 260;
  PlaybackPosition m_clock;
  uint64_t m_track = 0;
  float m_shown = 0;  // the value in the last painted frame
  bool m_painted = false;
};
}  // namespace cr
