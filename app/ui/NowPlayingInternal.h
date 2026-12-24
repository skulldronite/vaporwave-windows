// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include "ui/NowPlaying.h"
#include "ui/NowPlayingRows.h"
#include "ui/PanelDestination.h"
#include "ui/SelectableText.h"
#include "ui/SyncedLyrics.h"
#include "ui/VolumeButton.h"

namespace cr {

namespace now_playing_detail {

class ClickImage : public ImageView {
 public:
  explicit ClickImage(float radius) : ImageView(radius) {}
  bool pointer(const PointerEvent& e) override {
    if (!onClick) return false;
    if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
      onClick();
      return true;
    }
    return e.type == PointerEvent::Down && e.button == 1;
  }
  void hover(bool on) override {
    if (onClick) H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  }
  std::function<void()> onClick;
};

struct GlowMasks {
  uint32_t gen = 0;
  ComPtr<ID2D1Bitmap1> wide, tight;
  // The cover is 400 units wide in the mask. Windows blends every pixel of a layer, transparent or
  // not, so each mask is only as big as its blur needs: the margin around the cover is about 3.5
  // times the blur's spread, where the glow has faded to nothing.
  static constexpr float kCover = 400;
  static constexpr float kWideBlur = 60, kWideSize = 840;
  static constexpr float kTightBlur = 18, kTightSize = 544;
};

ComPtr<ID2D1Bitmap1> MakeMask(Gfx const& g, float blur, float size);

}  // namespace now_playing_detail

struct NowPlayingView::Impl {
  NowPlayingView& np;
  explicit Impl(NowPlayingView& n) : np(n) {}

  std::shared_ptr<IconButton> closeBtn, panelBtn, shuffle, prev, back5, play, fwd5, next, repeat,
      addPl, lyricsBtn, slowed, heart, nightcore, fxBtn, infoBtn;
  std::shared_ptr<VolumeButton> mute;
  std::shared_ptr<Slider> seek, volume;
  std::shared_ptr<Label> title, sub, pos, dur;
  std::shared_ptr<now_playing_detail::QueueCountLabel> panelTitle;
  std::shared_ptr<SelectableText> plainLabel;
  std::shared_ptr<now_playing_detail::ClickImage> cover, prevCover, nextCover;
  std::shared_ptr<Widget> panel;
  std::shared_ptr<IconButton> clear;
  std::shared_ptr<PanelDestination> destination;
  std::shared_ptr<VirtualItems> qItems;
  std::shared_ptr<SyncedLyrics> lyItems;
  std::shared_ptr<ScrollView> qScroll, lyScroll, plainScroll, lyricsNone;

  bool animateQueueRemoval = false;
  bool panelOpen = false, geomDirty = true, queueRevealPending = false;
  int tab = 0;                  // 0 queue, 1 lyrics
  AnimatedFloat lyricsAnim{0};  // the lyrics button grows in for a song with lyrics
  AnimatedFloat headerLyrics{0}, split{0}, glowPlay{0}, slide{1}, accT{1};
  float slideDir = 1;
  float headerLast = -1;
  Color accA, accB;
  mutable AccentRoles roleA{}, roleB{};
  mutable uint32_t roleVersion = ~0u;
  uint64_t seenTrack = ~0ull, seenQueue = ~0ull, seenUser = ~0ull;
  int lastSec = -1, lastDur = -1, lastRepeat = -1, lastLine = -2, lastQueuePos = -1;
  bool ready = false;
  vw::TrackId shownId = 0;
  bool lastPlaying = false, lastShuffle = false, lastFav = false, lastMuted = false,
       hasPrev = false, hasNext = false, lastLyrics = false;
  float lastVol = -1, lastSpeed = -1, lastPitch = -1;
  std::string coverKey;
  int coverPx = 0;  // decode size of the big cover (about its on-screen size: the GPU shows
                    // minified pictures with sparkles)
  [[nodiscard]] int wantPx() const {
    return std::clamp(static_cast<int>(std::ceil(carS * H()->scale() / 16.0f)) * 16, 256, 1280);
  }
  void loadCover();
  uint64_t token = 0;
  bool accentSet = false;
  now_playing_detail::GlowMasks glow;
  Rect artSlot{}, panelRect{};
  float carS = 0, carDx = 0, carSide = 0;
  int dragFrom = -1;
  std::vector<uint64_t> queueKeys;

  void build();
  void place();
  void updateTrack();
  void updateQueue();
  void updateLyrics(double posSec);
  void setPanel(bool on, bool animate = true);
  void setTab(int t, bool animate = true);
  void ensureGlow();
  // tells the compositor where and how the glow behind the cover looks (see gfx/Composition.h)
  void showGlow(Color acc, float amp, float light) const;
  [[nodiscard]] Color accent() const {
    return Ctl().user.settings.artColors && !Pal().highContrast ? Mix(accA, accB, accT.value())
                                                                : Pal().primary;
  }
  [[nodiscard]] AccentRoles accentRoles() const {
    if (roleVersion != PaletteVersion()) {
      roleA = AccentRolesFor(accA);
      roleB = AccentRolesFor(accB);
      roleVersion = PaletteVersion();
    }
    return MixAccentRoles(roleA, roleB, accT.value());
  }
  void setAccent(Color c) {
    if (c.r == accB.r && c.g == accB.g && c.b == accB.b) return;
    AccentRoles const current = accentRoles();
    accA = accent();
    roleA = current;
    roleB = AccentRolesFor(c);
    roleVersion = PaletteVersion();
    accB = c;
    accT.set(0);
    // Smoothstep spreads large colour changes more evenly than the former steep easing.
    accT.animateTo(1, 500, [](float t) { return t * t * (3 - 2 * t); });
  }
  void sideCover(bool prevSide);
  [[nodiscard]] static int queueCount() { return static_cast<int>(Ctl().queue.items().size()); }
  void queueDrag(int from, float dy, bool drop);  // QueueReorder.cpp
};

}  // namespace cr
