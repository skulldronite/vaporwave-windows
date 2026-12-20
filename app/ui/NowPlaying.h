// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The full-screen player: a carousel of covers (the playing song large, the previous and next
// smaller at the sides) with a soft glow in the cover's colour, the song's name, seek bar,
// transport and volume, and a side panel with the queue (drag to re-order) and the synced lyrics.
// It slides up from the bottom; dragging the player bar up opens it, dragging it down closes it.
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/Widget.h"

namespace cr {

// the playing song's cover colour (smoothly changing); false before the player has seen a song
bool PlayerArtColor(Color& c, bool& moving);
bool PlayerArtRoles(AccentRoles& roles, bool& moving);

class NowPlayingView : public Widget {
 public:
  NowPlayingView();
  ~NowPlayingView() override;
  NowPlayingView(const NowPlayingView&) = delete;
  NowPlayingView& operator=(const NowPlayingView&) = delete;
  NowPlayingView(NowPlayingView&&) = delete;
  NowPlayingView& operator=(NowPlayingView&&) = delete;

  float openness() const { return m_dragging ? m_dragOpen : m_open.value(); }
  void open();
  void close();
  // a finger / mouse pulling it: openness 0..1, then released with a speed (pixels per second,
  // upward positive)
  void beginDrag();
  void dragTo(float o);
  void endDrag(float speedUp);
  void openPanel(int tab);  // opens the player with the side panel on a tab (0 queue, 1 lyrics)

  std::function<void()> onOpenEffects;
  std::function<void(bool)> onVisibilityChanged;

  void tick();  // ~30 Hz: follows the controller
  Size measure(Size avail) override { return avail; }
  void arrange(Rect r) override;
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  bool directTouch() const override { return true; }
  bool key(const KeyEvent& e) override;

 private:
  struct Impl;
  std::unique_ptr<Impl> m;
  void syncVisibility();
  std::weak_ptr<Widget> m_restoreFocus;
  bool m_wantOpen = false, m_dragging = false;
  float m_dragOpen = 0, m_baseY = 0, m_height = 0;
  AnimatedFloat m_open{0};
  // pull-down gesture
  bool m_pressed = false, m_pulling = false;
  float m_pressY = 0, m_lastY = 0, m_speed = 0;
  double m_lastT = 0;
  friend struct Impl;
};

}  // namespace cr
