// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The bar at the bottom: the playing song (cover, title, artist), the transport buttons, the seek
// bar and the volume.
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/VolumeButton.h"
#include "ui/Widget.h"

namespace cr {

class PlayerBar : public Widget {
 public:
  PlayerBar();
  Size measure(Size avail) override { return Size{.w = avail.w, .h = kHeight}; }
  void arrange(Rect r) override;
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  bool directTouch() const override { return true; }
  void tick();                     // reads the controller; redraws only what changed
  std::function<void()> onExpand;  // open the full-screen player
  std::function<void()> onOpenEffects;
  std::function<void(int tab)>
      onOpenPanel;                       // 0 queue, 1 lyrics: open the full player with that panel
  std::function<void()> onDragBegin;     // pulling the bar up
  std::function<void(float)> onDragBy;   // pixels pulled up so far
  std::function<void(float)> onDragEnd;  // released, with the upward speed in px/s
  static constexpr float kHeight =
      94;  // 12 px taller than before: the extra goes above the controls
  static constexpr float kShift =
      1;  // the controls sit this much lower than the 92 px layout they were drawn for

 private:
  void updateTrack();
  void layoutRight();
  std::shared_ptr<ImageView> m_cover;
  std::shared_ptr<Label> m_title, m_artist, m_pos, m_dur;
  std::shared_ptr<IconButton> m_expand, m_slow, m_fast, m_shuffle, m_prev, m_play, m_next, m_repeat,
      m_heart, m_queue, m_lyrics, m_fx;
  std::shared_ptr<VolumeButton> m_mute;
  std::shared_ptr<Slider> m_seek, m_volume;
  uint64_t m_seenTrack = ~0ull, m_seenUser = ~0ull;
  int m_lastSec = -1, m_lastDur = -1, m_lastRepeat = -1;
  bool m_lastPlaying = false, m_lastShuffle = false, m_lastFav = false, m_lastMuted = false,
       m_lastHas = false;
  float m_lastVol = -1, m_lastSpeed = -1, m_lastPitch = -1;
  uint64_t m_coverToken = 0;
  AnimatedFloat m_lyricsSlot{0};
  bool m_lastLyrics = false, m_ready = false, m_compact = false;
  bool m_pressed = false, m_pulling = false;
  float m_pressY = 0, m_lastY = 0, m_speed = 0;
  double m_lastT = 0;
};

}  // namespace cr
