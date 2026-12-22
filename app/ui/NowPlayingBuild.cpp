// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/Automation.h"
#include "ui/DefaultArt.h"
#include "ui/MatIcons.h"
#include "ui/NowPlayingInternal.h"
#include "ui/PlaybackFxButton.h"
#include "ui/PlaybackSeekSlider.h"
#include "ui/TempoModes.h"
#include "ui/TrackDetails.h"
#include "ui/TrackList.h"
#include "ui/TransitionPane.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cr {

using namespace now_playing_detail;

void NowPlayingView::Impl::build() {
  auto& c = np;
  auto const addTo = [&](std::shared_ptr<Widget> w) { c.add(std::move(w)); };
  TextStyle t;
  t.size = 28;
  t.weight = 750;
  t.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  TextStyle s;
  s.size = 15;
  s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  TextStyle tm;
  tm.size = 12.5f;
  tm.trim = false;
  title = std::make_shared<Label>(Tr(L"Nothing Playing"), t);
  sub = std::make_shared<Label>(Tr(L"Pick a song to start"), s, true);
  pos = std::make_shared<Label>(L"0:00", tm, true);
  TextStyle right = tm;
  right.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
  pos->style = right;
  dur = std::make_shared<Label>(L"0:00", tm, true);

  cover = std::make_shared<ClickImage>(26.0f);
  cover->placeholder = mat::MusicNote;
  prevCover = std::make_shared<ClickImage>(20.0f);
  nextCover = std::make_shared<ClickImage>(20.0f);
  prevCover->onClick = [] { Ctl().prevTrack(); };
  nextCover->onClick = [] { Ctl().nextTrack(); };
  prevCover->a11y.name = Tr(L"Previous song");
  nextCover->a11y.name = Tr(L"Next song");
  prevCover->a11y.role = Role::Button;
  nextCover->a11y.role = Role::Button;
  prevCover->tooltip = Tr(L"Previous song");
  nextCover->tooltip = Tr(L"Next song");

  closeBtn =
      std::make_shared<IconButton>(mat::KeyboardArrowDown, 30.0f, 48.0f, [&c] { c.close(); });
  closeBtn->a11y.name = Tr(L"Close the full-screen player");
  closeBtn->tooltip = Tr(L"Close");
  panelBtn = std::make_shared<IconButton>(mat::QueueMusic, 24.0f, 44.0f, [this] {
    if (!panelOpen) setTab(0, false);
    setPanel(!panelOpen);
  });
  panelBtn->a11y.name = Tr(L"Queue and lyrics");
  panelBtn->tooltip = Tr(L"Queue and lyrics");

  infoBtn = std::make_shared<IconButton>(
      L"\xE946", 20.0f, 44.0f,
      [] {
        if (Ctl().hasCur) ShowTrackDetails(Ctl().cur);
      },
      false, L"Segoe Fluent Icons");
  infoBtn->a11y.name = Tr(L"Track Information");
  infoBtn->tooltip = Tr(L"Track Information");
  infoBtn->setEnabled(Ctl().hasCur);

  fxBtn = std::make_shared<PlaybackFxButton>([this] {
    np.close();
    if (np.onOpenEffects) np.onOpenEffects();
  });
  fxBtn->a11y.name = Tr(L"FX Studio");
  fxBtn->tooltip = Tr(L"FX Studio");

  shuffle = std::make_shared<IconButton>(mat::Shuffle, 24.0f, 44.0f,
                                         [] { Ctl().setShuffle(!Ctl().queue.shuffle()); });
  shuffle->setShuffleState(false, false);
  shuffle->a11y.name = Tr(L"Shuffle");
  shuffle->tooltip = Tr(L"Shuffle");
  prev = std::make_shared<IconButton>(mat::SkipPrevious, 32.0f, 48.0f, [] { Ctl().prevTrack(); });
  prev->bumpOnClick();
  prev->a11y.name = Tr(L"Previous");
  prev->tooltip = Tr(L"Previous");
  back5 = std::make_shared<IconButton>(mat::SeekBack, 28.0f, 44.0f, [] { Ctl().seekRelative(-5); });
  back5->spinOnClick(-1);
  back5->setBadge(L"5");
  back5->a11y.name = Tr(L"Back 5 seconds");
  back5->tooltip = Tr(L"Back 5 seconds");
  play = std::make_shared<IconButton>(
      mat::Play, 30.0f, 68.0f,
      [this] {
        Ctl().togglePlay();
        play->setPlaying(Ctl().audio.playing());
      },
      true);
  play->enableMorph(false);
  play->a11y.name = Tr(L"Play");
  play->tooltip = Tr(L"Play / Pause");
  fwd5 =
      std::make_shared<IconButton>(mat::SeekForward, 28.0f, 44.0f, [] { Ctl().seekRelative(5); });
  fwd5->spinOnClick(1);
  fwd5->setBadge(L"5");
  fwd5->a11y.name = Tr(L"Forward 5 seconds");
  fwd5->tooltip = Tr(L"Forward 5 seconds");
  next = std::make_shared<IconButton>(mat::SkipNext, 32.0f, 48.0f, [] { Ctl().nextTrack(); });
  next->bumpOnClick();
  next->a11y.name = Tr(L"Next");
  next->tooltip = Tr(L"Next");
  repeat = std::make_shared<IconButton>(mat::Repeat, 24.0f, 44.0f, [] { Ctl().cycleRepeat(); });
  repeat->setRepeatState(0, false);
  repeat->a11y.name = Tr(L"Repeat");
  repeat->tooltip = Tr(L"Repeat");
  addPl = std::make_shared<IconButton>(mat::AddCircle, 28.0f, 44.0f, [this] {
    if (Ctl().hasCur) ShowAddToPlaylistMenu(Ctl().cur.id, addPl->toWindow(Point{.x = 0, .y = -4}));
  });
  addPl->a11y.name = Tr(L"Add to Playlist");
  addPl->tooltip = Tr(L"Add to Playlist");
  lyricsBtn = std::make_shared<IconButton>(mat::Lyrics, 24.0f, 44.0f, [this] {
    if (panelOpen && tab == 1)
      setPanel(false);
    else
      np.openPanel(1);
  });
  lyricsBtn->a11y.name = Tr(L"Lyrics");
  lyricsBtn->tooltip = Tr(L"Lyrics");
  lyricsBtn->visible = false;  // only for songs with lyrics: it fades and grows in and out
  slowed = MakeTempoButton(false, 40);
  heart = std::make_shared<IconButton>(mat::FavoriteBorder, 28.0f, 46.0f, [] {
    if (Ctl().hasCur) Ctl().toggleFavourite(Ctl().cur.id);
  });
  heart->setHeartState(false, false);
  heart->a11y.name = Tr(L"Favourite");
  heart->tooltip = Tr(L"Favourite");
  nightcore = MakeTempoButton(true, 40);
  mute = std::make_shared<VolumeButton>(24.0f, 40.0f, [] { Ctl().setMuted(!Ctl().muted()); });
  mute->a11y.name = Tr(L"Mute");
  mute->tooltip = Tr(L"Mute");
  for (auto* button : {fxBtn.get(), panelBtn.get(), infoBtn.get(), prev.get(), next.get(),
                       lyricsBtn.get(), static_cast<IconButton*>(mute.get())})
    button->setNoShrink();
  seek = std::make_shared<PlaybackSeekSlider>();
  seek->alwaysShowThumb = true;
  seek->a11y.name = Tr(L"Seek");
  seek->onChange = [this](float v, bool final) {
    double const d = Ctl().audio.duration();
    if (final)
      Ctl().seekTo(v * d);
    else
      pos->setTextNoLayout(Wide(vw::FormatDuration(v * d)));
  };
  volume = std::make_shared<Slider>();
  volume->animateClicks = true;
  volume->a11y.name = Tr(L"Volume");
  volume->onChange = [](float v, bool) { Ctl().setVolume(v); };

  // the side panel
  panel = std::make_shared<TransitionPane>();
  panel->a11y.role = Role::Pane;
  panel->a11y.name = Tr(L"Queue and lyrics");
  destination = std::make_shared<PanelDestination>([this] { setTab(tab == 0 ? 1 : 0); });
  clear = std::make_shared<QueueClearButton>([this] {
    animateQueueRemoval = true;
    Ctl().queue.clearUpcoming();
    ++Ctl().queueSerial;
  });
  TextStyle pt;
  pt.size = 18;
  pt.weight = 600;
  pt.trim = false;
  panelTitle = std::make_shared<QueueCountLabel>(pt);
  qItems = std::make_shared<VirtualItems>();
  qItems->itemHeight = 56;
  qItems->gapY = 2;
  qItems->padding = Insets(8, 2, 8, 10);
  qItems->create = [] { return std::make_shared<QueueRow>(); };
  qItems->bind = [this](Widget& w, int i) {
    auto& row = dynamic_cast<QueueRow&>(w);
    const auto& items = Ctl().queue.items();
    if (i < 0 || std::cmp_greater_equal(i, items.size())) return;
    const vw::Track* tr = Ctl().snap ? Ctl().snap->find(items[static_cast<size_t>(i)].id) : nullptr;
    row.setData(i, tr, i == Ctl().queue.current());
    row.onPlay = [](int p) { Ctl().playQueuePosition(p); };
    row.onRemove = [](int p) {
      Ctl().queue.remove(p);
      ++Ctl().queueSerial;
    };
    row.dragMove = [this](int from, float dy) { queueDrag(from, dy, false); };
    row.dragEnd = [this](int from, float dy) { queueDrag(from, dy, true); };
    row.controllerStep = [this](int from, int step) {
      int const to = std::clamp(from + step, 0, std::max(0, queueCount() - 1));
      queueDrag(from, static_cast<float>(step) * 58, true);
      updateQueue();
      float const top = static_cast<float>(to) * 58;
      if (top < qScroll->offset()) qScroll->scrollTo(top, false);
      else if (top + 58 > qScroll->offset() + qScroll->bounds().h)
        qScroll->scrollTo(top + 58 - qScroll->bounds().h, false);
      if (auto* moved = dynamic_cast<QueueRow*>(qItems->realized(to))) moved->focusMoveGrip();
    };
  };
  qScroll = std::make_shared<ScrollView>();
  qScroll->setContent(qItems);
  qScroll->a11y.role = Role::List;
  qScroll->a11y.name = Tr(L"Queue");
  lyItems = std::make_shared<SyncedLyrics>();
  lyItems->onSeek = [](int index) {
    auto const& lyrics = Ctl().lyrics;
    if (index >= 0 && std::cmp_less(index, lyrics.lines.size()))
      Ctl().seekTo(lyrics.lines[static_cast<size_t>(index)].timeSec);
  };
  lyScroll = std::make_shared<ScrollView>();
  lyScroll->setContent(lyItems);
  lyScroll->a11y.role = Role::List;
  lyScroll->a11y.name = Tr(L"Lyrics");
  TextStyle pl;
  pl.size = 18;
  pl.weight = 500;
  pl.lineHeight = 30;
  pl.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  pl.trim = false;
  plainLabel = std::make_shared<SelectableText>(L"");
  plainLabel->style = pl;
  auto const plainBox = std::make_shared<Stack>(true);
  plainBox->padding = Insets(26, 16, 26, 40);
  plainBox->cross = Align::Stretch;
  plainBox->add(plainLabel);
  plainScroll = std::make_shared<ScrollView>();
  plainScroll->setContent(plainBox);
  plainScroll->a11y.role = Role::Pane;
  plainScroll->a11y.name = Tr(L"Lyrics");
  auto const empty = std::make_shared<Stack>(true);
  empty->spacing = 8;
  empty->cross = Align::Stretch;
  empty->maxWidth = 340;
  empty->padding = Insets(4, 8, 4, 8);
  TextStyle ln;
  ln.family = L"Vaporwave Icons";
  ln.size = 54;
  ln.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  empty->add(std::make_shared<Label>(mat::Lyrics, ln, true));
  ln.family = L"Segoe UI Variable Text";
  ln.size = 18;
  ln.weight = 650;
  ln.trim = false;
  empty->add(std::make_shared<Label>(Tr(L"No Lyrics for This Song"), ln));
  ln.size = 13.5f;
  ln.weight = 400;
  empty->add(std::make_shared<Label>(
      Tr(L"Put a .lrc file with the same name next to the song, or embed lyrics in its tags."), ln,
      true));
  lyricsNone = std::make_shared<ScrollView>();
  lyricsNone->centerVertically = true;
  lyricsNone->setContent(empty);
  for (const auto& w : std::initializer_list<std::shared_ptr<Widget>>{
           destination, clear, panelTitle, qScroll, lyScroll, plainScroll, lyricsNone})
    panel->add(w);

  for (const auto& w : std::initializer_list<std::shared_ptr<Widget>>{
           prevCover, nextCover, cover, title,  sub,      pos,     seek,     dur,       shuffle,
           prev,      back5,     play,  fwd5,   next,     repeat,  addPl,    lyricsBtn, slowed,
           heart,     nightcore, mute,  volume, closeBtn, infoBtn, panelBtn, fxBtn,     panel})
    addTo(w);
  panel->visible = false;
  accA = accB = Pal().primary;
  setTab(0);
}

void NowPlayingView::Impl::setTab(int t, bool animate) {
  bool const changed = tab != t;
  tab = t;
  destination->setBack(t == 1);
  destination->setShown(t == 1 || Ctl().lyrics.has, animate);
  auto const& L = Ctl().lyrics;
  bool const lyr = t == 1;
  qScroll->visible = !lyr;
  float const headerTarget = lyr ? 1.0f : 0.0f;
  if (!animate)
    headerLyrics.set(headerTarget);
  else if (headerLyrics.target() != headerTarget)
    headerLyrics.animateTo(headerTarget, 260);
  clear->setEnabled(!lyr);
  clear->a11y.exposed = !lyr;
  lyScroll->visible = lyr && L.has && L.synced;
  plainScroll->visible = lyr && L.has && !L.synced;
  lyricsNone->visible = lyr && !L.has;
  Widget* body = !lyr    ? qScroll.get()
                 : L.has ? (L.synced ? lyScroll.get() : plainScroll.get())
                         : lyricsNone.get();
  static_cast<TransitionPane&>(*panel).selectBody(body, animate);
  panelTitle->a11y.exposed = !lyr;
  panelTitle->setCount(queueCount(), false);
  geomDirty = true;
  cr::NowPlayingView::invalidateLayout();
  if (!lyr && changed) {
    int const cur = Ctl().queue.current();
    if (cur >= 0) qScroll->scrollTo(static_cast<float>(std::max(0, cur - 1)) * 58.0f, animate);
  }
  lastLine = -2;
}

void NowPlayingView::Impl::setPanel(bool on, bool animate) {
  if (on && !panelOpen) queueRevealPending = true;
  panelOpen = on;
  if (animate)
    split.animateTo(on ? 1.0f : 0.0f, 380);
  else
    split.set(on ? 1.0f : 0.0f);
  panelBtn->setActive(on);
  panelBtn->tooltip = on ? Tr(L"Close panel") : Tr(L"Queue and lyrics");
  panel->visible = on || split.value() > 0.001f;
  if (on) {
    updateQueue();
    setTab(Ctl().lyrics.has && tab == 1 ? 1 : 0, animate);
  }
  geomDirty = true;
  UiaStructureChanged();
  cr::NowPlayingView::invalidate();
}

void NowPlayingView::openPanel(int tab) {
  bool const entering = !m_wantOpen;
  m->setPanel(true, !entering);
  m->setTab(tab == 1 && Ctl().lyrics.has ? 1 : 0, !entering);
  if (entering && m->tab == 0) {
    int const current = Ctl().queue.current();
    m->qScroll->scrollTo(static_cast<float>(std::max(0, current - 1)) * 58.0f, false);
  }
  open();
}

}  // namespace cr
