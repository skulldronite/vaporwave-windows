// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "core/App.h"
#include "ui/Controls.h"
#include "ui/PlaybackMotion.h"
#include "ui/TempoModes.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cr {
// Both buttons share one sample and envelope per frame, reusing the playback FFT.
// Reading these broad measured bands never selects a visualizer mode.
class PlaybackFxButton : public IconButton {
 public:
  explicit PlaybackFxButton(std::function<void()> action)
      : IconButton(L"", 24, 44, std::move(action)) {
    animateActiveColor();
  }
  void paint(Painter& painter) override {
    setActive(Ctl().hasCur && !IsTempo(Ctl().audio.speed(), Ctl().audio.pitch(), 1, 1));
    IconButton::paint(painter);
  }

 protected:
  void paintGlyph(Painter& painter, Rect r, Color ink) override {
    auto& motion = sharedMotion();
    bool const playing = Ctl().hasCur && Ctl().audio.playing();
    double const now = FrameTimeMs();
    if (now != motion.frame) {
      float const dt = static_cast<float>(std::clamp(now - motion.frame, 0.0, 100.0));
      if (motion.track != Ctl().cur.id || now < motion.frame) {
        motion.level.fill(0.14f);
        motion.sample.fill(0);
        motion.polled = -1000;
        motion.track = Ctl().cur.id;
      }
      if (playing && now - motion.polled >= 33) {
        Ctl().audio.playbackSpectrum(motion.sample.data(), static_cast<int>(motion.sample.size()));
        motion.polled = now;
      }
      for (size_t i = 0; i < idle.size(); ++i) {
        float const target = playing ? PlaybackFxHeight(motion.sample[i]) : idle[i];
        float tau = 220.0f;
        if (playing) tau = target > motion.level[i] ? 30.0f : 110.0f;
        motion.level[i] += (target - motion.level[i]) * (1 - std::exp(-dt / tau));
      }
      motion.frame = now;
    }
    bool settling = false;
    for (size_t i = 0; i < motion.level.size(); ++i) {
      float const barHeight = 20 * motion.level[i];
      painter.fillRound({.x = (r.w - 23) / 2 + static_cast<float>(i) * 5,
                         .y = (r.h + 20) / 2 - barHeight,
                         .w = 3,
                         .h = barHeight},
                        1.5f, ink);
      settling = settling || std::abs(motion.level[i] - idle[i]) > 0.002f;
    }
    if (playing || settling) invalidate();
  }

 private:
  static constexpr std::array<float, 5> idle{0.24f, 0.54f, 0.78f, 0.54f, 0.24f};
  struct Motion {
    std::array<float, 5> sample{};
    std::array<float, 5> level = idle;
    double frame = -1, polled = -1000;
    vw::TrackId track = 0;
  };
  static Motion& sharedMotion() {
    static Motion value;
    return value;
  }
};
}  // namespace cr
