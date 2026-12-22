// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/PlayerBar.h"

#include "core/App.h"
#include "ui/AccentRoles.h"
#include "ui/Icons.h"
#include "ui/MatIcons.h"
#include "ui/NowPlaying.h"
#include "ui/PlaybackFxButton.h"
#include "ui/PlaybackSeekSlider.h"
#include "ui/TempoModes.h"
#include "util/I18n.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <algorithm>
#include <numeric>

namespace cr {

PlayerBar::PlayerBar() : m_cover(std::make_shared<ImageView>(12.0f)) {
  a11y.role = Role::Pane;
  a11y.name = Tr(L"Player");
  m_cover->placeholder = mat::MusicNote;
  TextStyle t;
  t.size = 14.5f;
  t.weight = 650;
  TextStyle s;
  s.size = 12.5f;
  TextStyle tm;
  tm.size = 12;
  tm.trim = false;
  m_title = std::make_shared<Label>(Tr(L"Nothing Playing"), t);
  m_artist = std::make_shared<Label>(Tr(L"Pick a song to start"), s, true);
  m_pos = std::make_shared<Label>(L"0:00", tm, true);
  m_dur = std::make_shared<Label>(L"0:00", tm, true);
  TextStyle right = tm;
  right.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
  m_pos->style = right;

  m_expand = std::make_shared<IconButton>(mat::OpenInFull, 13.0f, 26.0f, [this] {
    if (onExpand) onExpand();
  });
  m_expand->a11y.name = Tr(L"Open the full-screen player");
  m_expand->tooltip = Tr(L"Now Playing");
  m_slow = MakeTempoButton(false, 36);
  m_fast = MakeTempoButton(true, 36);
  m_shuffle = std::make_shared<IconButton>(mat::Shuffle, 22.0f, 40.0f,
                                           [] { Ctl().setShuffle(!Ctl().queue.shuffle()); });
  m_shuffle->setShuffleState(false, false);
  m_shuffle->a11y.name = Tr(L"Shuffle");
  m_shuffle->tooltip = Tr(L"Shuffle");
  m_prev = std::make_shared<IconButton>(mat::SkipPrevious, 28.0f, 44.0f, [] { Ctl().prevTrack(); });
  m_prev->bumpOnClick();
  m_prev->a11y.name = Tr(L"Previous");
  m_prev->tooltip = Tr(L"Previous");
  m_play = std::make_shared<IconButton>(
      mat::Play, 22.0f, 50.0f,
      [this] {
        Ctl().togglePlay();
        m_play->setPlaying(Ctl().audio.playing());
      },
      true);
  m_play->enableMorph(false);
  m_play->a11y.name = Tr(L"Play");
  m_play->tooltip = Tr(L"Play / Pause");
  m_next = std::make_shared<IconButton>(mat::SkipNext, 28.0f, 44.0f, [] { Ctl().nextTrack(); });
  m_next->bumpOnClick();
  m_next->a11y.name = Tr(L"Next");
  m_next->tooltip = Tr(L"Next");
  m_repeat = std::make_shared<IconButton>(mat::Repeat, 22.0f, 40.0f, [] { Ctl().cycleRepeat(); });
  m_repeat->setRepeatState(0, false);
  m_repeat->a11y.name = Tr(L"Repeat");
  m_repeat->tooltip = Tr(L"Repeat");
  m_fx = std::make_shared<PlaybackFxButton>([this] {
    if (onOpenEffects) onOpenEffects();
  });
  m_fx->a11y.name = m_fx->tooltip = Tr(L"FX Studio");
  m_heart = std::make_shared<IconButton>(mat::FavoriteBorder, 22.0f, 40.0f, [] {
    if (Ctl().hasCur) Ctl().toggleFavourite(Ctl().cur.id);
  });
  m_heart->setHeartState(false, false);
  m_heart->a11y.name = Tr(L"Favourite");
  m_heart->tooltip = Tr(L"Favourite");
  m_lyrics = std::make_shared<IconButton>(mat::Lyrics, 22.0f, 40.0f, [this] {
    if (onOpenPanel) onOpenPanel(1);
  });
  m_lyrics->a11y.name = Tr(L"Lyrics");
  m_lyrics->tooltip = Tr(L"Lyrics");
  m_queue = std::make_shared<IconButton>(mat::QueueMusic, 22.0f, 40.0f, [this] {
    if (onOpenPanel) onOpenPanel(0);
  });
  m_queue->a11y.name = Tr(L"Queue");
  m_queue->tooltip = Tr(L"Queue");
  m_mute = std::make_shared<VolumeButton>(20.0f, 40.0f, [] { Ctl().setMuted(!Ctl().muted()); });
  m_mute->a11y.name = Tr(L"Mute");
  m_mute->tooltip = Tr(L"Mute");
  for (auto* button : {m_prev.get(), m_next.get(), m_lyrics.get(), m_fx.get(), m_queue.get(),
                       static_cast<IconButton*>(m_mute.get())})
    button->setNoShrink();

  m_seek = std::make_shared<PlaybackSeekSlider>();
  m_seek->a11y.name = Tr(L"Seek");
  m_seek->onChange = [this](float v, bool final) {
    double const dur = Ctl().audio.duration();
    if (final)
      Ctl().seekTo(v * dur);
    else
      m_pos->setTextNoLayout(Wide(vw::FormatDuration(v * dur)));
  };
  m_volume = std::make_shared<Slider>();
  m_volume->animateClicks = true;
  m_volume->a11y.name = Tr(L"Volume");
  m_volume->setValue(0.85f);
  m_volume->onChange = [](float v, bool) { Ctl().setVolume(v); };

  for (const auto& w : std::initializer_list<std::shared_ptr<Widget>>{
           m_cover, m_title, m_artist, m_expand, m_slow, m_fast,  m_shuffle,
           m_prev,  m_play,  m_next,   m_repeat, m_pos,  m_seek,  m_dur,
           m_heart, m_fx,    m_lyrics, m_queue,  m_mute, m_volume})
    add(w);
  m_lyrics->visible = false;  // shown only for songs with lyrics: its slot opens and closes
  m_lyricsSlot.set(0);
}

void PlayerBar::arrange(Rect r) {
  m_bounds = r;
  bool const compact = r.w < 1050;
  if (compact != m_compact) {
    m_compact = compact;
    m_volume->setEnabled(!compact);
    m_mute->setEnabled(!compact);
    m_volume->visible = m_mute->visible = !compact;
  }
  const float pad = 16;
  float const leftW = std::clamp(r.w * 0.27f, 220.0f, 380.0f);
  float const rightW = m_compact ? 160.0f : std::clamp(r.w * 0.27f, 260.0f, 380.0f);
  const float cx0 = pad + leftW + 12, cx1 = r.w - pad - rightW - 12;
  float const cw = std::max(200.0f, cx1 - cx0);
  // left: cover + text
  m_cover->arrange(Rect{.x = pad, .y = 15, .w = 62, .h = 62});
  const float tx = pad + 62 + 14, tw = std::max(40.0f, leftW - 62 - 14);
  m_title->arrange(Rect{.x = tx, .y = 24, .w = tw, .h = 20});
  TextStyle s;
  s.size = 12.5f;
  float const aw = std::min(
      m_expand->visible ? tw - 28 : tw,  // the expand button sits after the text, when there is one
      std::ceil(H()->text().measure(m_artist->text(), s, tw).widthIncludingTrailingWhitespace));
  m_artist->arrange(Rect{.x = tx, .y = 48, .w = std::max(20.0f, aw), .h = 18});
  m_expand->arrange(Rect{.x = tx + std::max(20.0f, aw) + 4, .y = 44, .w = 26, .h = 26});
  // centre: transport row, then the seek bar
  float const bx = cx0 + cw / 2;
  float const gap = 8;
  struct B {
    std::shared_ptr<IconButton> w;
    float s = 0;
  };
  const B row[] = {{.w = m_slow, .s = 44}, {.w = m_shuffle, .s = 40}, {.w = m_prev, .s = 44},
                   {.w = m_play, .s = 50}, {.w = m_next, .s = 44},    {.w = m_repeat, .s = 40},
                   {.w = m_fast, .s = 44}};
  float const total = std::accumulate(std::begin(row), std::end(row), gap * 6,
                                      [](float sum, const B& button) { return sum + button.s; });
  float x = bx - total / 2;
  bool const rtl = vw::CurrentLanguage().rtl;  // the window is mirrored, the transport row is not
  for (auto const& b : row) {
    float const left = rtl ? 2 * bx - x - b.s : x;
    b.w->arrange(Rect{.x = left, .y = 6 + (56 - b.s) / 2, .w = b.s, .h = b.s});
    x += b.s + gap;
  }
  const float sw = std::min(cw, 640.0f), sx = bx - sw / 2;
  m_pos->arrange(Rect{.x = sx, .y = 66, .w = 44, .h = 16});
  m_seek->arrange(Rect{.x = sx + 52, .y = 62, .w = std::max(40.0f, sw - 104), .h = 24});
  m_dur->arrange(Rect{.x = sx + sw - 44, .y = 66, .w = 44, .h = 16});
  for (auto const& k :
       m_kids) {  // everything but the right cluster (laid out by layoutRight) moves down by kShift
    if (k == m_volume || k == m_mute || k == m_queue || k == m_heart || k == m_lyrics || k == m_fx)
      continue;
    k->setPosition(k->bounds().x, k->bounds().y + kShift);
  }
  layoutRight();
}

// right cluster: [lyrics] heart  queue  mute  volume. The lyrics slot opens / closes, the heart
// slides with it.
void PlayerBar::layoutRight() {
  float rx = m_bounds.w - 16;
  if (!m_compact) {
    m_volume->arrange(Rect{.x = rx - 104, .y = 34 + kShift, .w = 104, .h = 24});
    rx -= 104 + 4;
    rx -= 40;
    m_mute->arrange(Rect{.x = rx, .y = 26 + kShift, .w = 40, .h = 40});
  }
  for (auto* button : {m_queue.get(), m_heart.get(), m_fx.get()}) {
    rx -= 40;
    button->arrange(Rect{.x = rx, .y = 26 + kShift, .w = 40, .h = 40});
  }
  float const slot = m_lyricsSlot.value();
  m_lyrics->visible = slot > 0.002f;
  if (m_lyrics->visible) {
    rx -= 40 * slot;
    m_lyrics->arrange(Rect{.x = rx, .y = 26 + kShift, .w = 40, .h = 40});
    m_lyrics->setPresence(slot);
  }
}

void PlayerBar::paint(Painter& p) {
  // the controls take the cover's colour when the setting is on (or the theme's own accent when it
  // is off)
  {
    Color c{.r = -1, .g = 0, .b = 0, .a = 1};
    bool moving = false;
    AccentRoles roles{};
    if (!Pal().highContrast && Ctl().user.settings.barArtColors && Ctl().hasCur &&
        PlayerArtColor(c, moving) && PlayerArtRoles(roles, moving)) {
      if (moving) invalidate();
    } else
      c = Color{.r = -1, .g = 0, .b = 0, .a = 1};
    for (auto* b : {m_play.get(), m_shuffle.get(), m_repeat.get(), m_heart.get(), m_slow.get(),
                    m_fast.get(), m_lyrics.get(), m_fx.get()}) {
      if (c.r >= 0)
        b->setTintRoles(roles);
      else
        b->setTint(c);
    }
    Color const ink = c.r >= 0 ? roles.ink : c;  // the bars sit on the bar's surface
    m_seek->fill = ink;
    m_volume->fill = ink;
  }
  if (m_lyricsSlot.moving()) {
    layoutRight();
    invalidate();
  }
  p.fillRect(localBounds(), Pal().surface);
  p.fillRect(Rect{.x = 0, .y = 0, .w = m_bounds.w, .h = 1}, WithAlpha(Pal().outlineVar, 0.5f));
  paintChildren(p);
}

bool PlayerBar::pointer(const PointerEvent& e) {
  float const y = toWindow(e.pos).y;
  double const now = NowMs();
  if (e.type == PointerEvent::Down && e.button == 1) {
    m_pressed = true;
    m_pulling = false;
    m_pressY = m_lastY = y;
    m_speed = 0;
    m_lastT = now;
    H()->capture(this);
    return true;
  }
  if (e.type == PointerEvent::Move && m_pressed) {
    if (!m_pulling && m_pressY - y > 8) {
      m_pulling = true;
      if (onDragBegin) onDragBegin();
    }
    if (!m_pulling) return true;
    double const dt = (now - m_lastT) / 1000.0;
    if (dt > 0.004) {
      m_speed = 0.6f * m_speed + 0.4f * static_cast<float>((m_lastY - y) / dt);
      m_lastY = y;
      m_lastT = now;
    }
    if (onDragBy) onDragBy(m_pressY - y);
    return true;
  }
  if (e.type == PointerEvent::Up && m_pressed) {
    bool const was = m_pulling;
    m_pressed = m_pulling = false;
    H()->capture(nullptr);
    if (was) {
      if (onDragEnd) onDragEnd(m_speed);
    } else if (e.pos.y >= 0 && e.pos.y < m_bounds.h && Ctl().hasCur && onExpand)
      onExpand();  // a plain click on the bar opens the full player
    return true;
  }
  return m_pressed;
}

}  // namespace cr
