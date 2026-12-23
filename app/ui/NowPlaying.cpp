// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/AccentRoles.h"
#include "ui/Automation.h"
#include "ui/DefaultArt.h"
#include "ui/MatIcons.h"
#include "ui/NowPlayingInternal.h"
#include "ui/TrackList.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>

namespace cr {

using namespace now_playing_detail;

namespace {
struct AccentState {
  const Color* a = nullptr;
  const Color* b = nullptr;
  const AnimatedFloat* t = nullptr;
  std::function<AccentRoles()> roles;
};
AccentState& CurrentAccent() {
  static AccentState state;
  return state;
}
}  // namespace

Color& now_playing_detail::Accent() {
  static Color color{.r = -1, .g = 0, .b = 0, .a = 1};
  return color;
}

NowPlayingView::NowPlayingView() : m(std::make_unique<Impl>(*this)) {
  CurrentAccent().a = &m->accA;
  CurrentAccent().b = &m->accB;
  CurrentAccent().t = &m->accT;
  CurrentAccent().roles = [this] { return m->accentRoles(); };
  a11y.role = Role::Pane;
  a11y.name = Tr(L"Now playing");
  focusTrap = true;  // while it covers the page, controller focus stays inside it
  visible = false;
  m->build();
}
NowPlayingView::~NowPlayingView() {
  CurrentAccent().a = CurrentAccent().b = nullptr;
  CurrentAccent().t = nullptr;
  CurrentAccent().roles = {};
}

bool PlayerArtColor(Color& c, bool& moving) {
  if (CurrentAccent().a == nullptr) return false;
  c = Mix(*CurrentAccent().a, *CurrentAccent().b, CurrentAccent().t->value());
  moving = CurrentAccent().t->moving();
  return true;
}

bool PlayerArtRoles(AccentRoles& roles, bool& moving) {
  auto const& state = CurrentAccent();
  if ((state.a == nullptr) || (state.b == nullptr) || (state.t == nullptr)) return false;
  roles = state.roles();
  moving = state.t->moving();
  return true;
}

// opening, closing, dragging
void NowPlayingView::syncVisibility() {
  bool const shown = openness() > 0.001f || m_dragging || m_wantOpen;
  if (shown == visible) return;
  visible = shown;
  if (shown && H()->focus() != nullptr) m_restoreFocus = H()->focus()->weak_from_this();
  if (onVisibilityChanged) onVisibilityChanged(shown);
  UiaStructureChanged();
  if (shown) {
    H()->setFocus(m->closeBtn.get());
  } else {
    auto const previous = m_restoreFocus.lock();
    bool available = previous != nullptr;
    for (Widget const* ancestor = previous.get(); ancestor != nullptr;
         ancestor = ancestor->parent())
      available =
          available && ancestor->visible && ancestor->a11y.enabled && ancestor->a11y.exposed;
    H()->setFocus(available ? previous.get() : nullptr);
    m_restoreFocus.reset();
  }
}

void NowPlayingView::open() {
  if (m_wantOpen) return;
  m_wantOpen = true;
  syncVisibility();
  m->lastQueuePos = -1;
  m->ready = false;  // the first tick after opening syncs the buttons without playing their effects
  m_open.animateTo(1, 320);
  invalidateLayout();
}
void NowPlayingView::close() {
  m_wantOpen = false;
  m_open.animateTo(0, 280);
  invalidate();
}
void NowPlayingView::beginDrag() {
  float const previous = openness();
  m_dragging = true;
  m_dragOpen = previous;
  syncVisibility();
  m->ready = false;
  tick();
  invalidate();
}
void NowPlayingView::dragTo(float o) {
  m_dragOpen = std::clamp(o, 0.0f, 1.0f);
  invalidate();
}
void NowPlayingView::endDrag(float speedUp) {
  float const o = m_dragOpen;
  m_dragging = false;
  m_open.set(o);
  bool const wasOpen = m_wantOpen;
  bool const shouldOpen =
      wasOpen ? o >= 0.7f && speedUp >= -700.0f : (o > 0.3f || speedUp > 700.0f);
  m_wantOpen = shouldOpen;
  m_open.animateTo(shouldOpen ? 1.0f : 0.0f, 260);
  invalidate();
}

bool NowPlayingView::pointer(const PointerEvent& e) {
  // pulling the player down from anywhere that is not a control or the side panel
  auto const nowT = static_cast<float>(NowMs());
  if (e.type == PointerEvent::Down && e.button == 1) {
    if (m->panel->visible && m->panelRect.contains(e.pos)) return false;
    m_pressed = true;
    m_pulling = false;
    m_pressY = m_lastY = toWindow(e.pos).y;
    m_speed = 0;
    m_lastT = nowT;
    H()->capture(this);
    return true;
  }
  if (e.type == PointerEvent::Move && m_pressed) {
    float const y = toWindow(e.pos).y;
    if (!m_pulling && y - m_pressY > 10) {
      m_pulling = true;
      beginDrag();
      m_dragOpen = 1;
    }
    if (!m_pulling) return true;
    double const dt = (nowT - m_lastT) / 1000.0;
    if (dt > 0.004) {
      m_speed = 0.6f * m_speed + 0.4f * static_cast<float>((y - m_lastY) / dt);
      m_lastY = y;
      m_lastT = nowT;
    }
    dragTo(1.0f - (y - m_pressY) / std::max(100.0f, m_height));
    return true;
  }
  if (e.type == PointerEvent::Up && m_pressed) {
    bool const was = m_pulling;
    m_pressed = false;
    m_pulling = false;
    H()->capture(nullptr);
    if (was) endDrag(-m_speed);
    return true;
  }
  return m_pressed;
}

bool NowPlayingView::key(const KeyEvent& e) {
  if (e.vk == VK_ESCAPE) {
    close();
    return true;
  }
  return false;
}

// painting
void NowPlayingView::paint(Painter& p) {
  float const o = openness();
  if (!visible) {
    H()->gfx().comp().hideGlow();
    return;
  }
  if (m_open.moving()) invalidate();
  auto& im = *m;
  // follow the slide: the view sits below the title bar and rises from the bottom edge
  setPosition(m_bounds.x, m_baseY + (1 - o) * m_height);
  if (im.geomDirty || im.split.moving() || im.headerLast != im.headerLyrics.value()) im.place();
  if (im.queueRevealPending && im.tab == 0 && im.qScroll->bounds().h > 0) {
    im.queueRevealPending = false;
    im.qScroll->scrollTo(static_cast<float>(std::max(0, Ctl().queue.current() - 1)) * 58, false);
  }
  bool const panelVisible = im.panelOpen || im.split.value() > 0.001f;
  if (im.panel->visible != panelVisible) {
    im.panel->visible = panelVisible;
    UiaStructureChanged();
  }

  // background: transparent, so the glow behind the window's drawing shows through
  p.save();
  p.punch(localBounds());

  // the glow behind the cover: composed by Windows, which also runs its pulse
  float const amp = im.glowPlay.value();
  constexpr float kGlowLevel = 2.0f / 3.0f;  // a third quieter than it used to be
  float const light = (Pal().dark ? 1.0f : 1.3f) * kGlowLevel;
  Color const cover = im.accent();  // the cover's own colour (the theme's when art colours are off)
  bool const fromCover = Ctl().user.settings.artColors && !Pal().highContrast;
  AccentRoles roles{};
  bool colourMoving = false;
  PlayerArtRoles(roles, colourMoving);
  Color const acc = fromCover ? roles.ink : cover;  // for text, bars and the glow
  Accent() = acc;
  for (auto* b : {im.play.get(), im.shuffle.get(), im.repeat.get(), im.heart.get(), im.slowed.get(),
                  im.nightcore.get(), im.panelBtn.get(), im.lyricsBtn.get(), im.fxBtn.get()}) {
    if (fromCover)
      b->setTintRoles(roles);
    else
      b->setTint(Color{.r = -1, .g = 0, .b = 0, .a = 1});
  }
  im.lyricsBtn->setActive(im.panelOpen && im.tab == 1);
  im.lyricsBtn->tooltip = im.panelOpen && im.tab == 1 ? Tr(L"Close Lyrics") : Tr(L"Lyrics");
  if (im.headerLyrics.moving()) invalidate();
  float const lyricsShown = im.lyricsAnim.value();
  im.lyricsBtn->visible = lyricsShown > 0.002f;
  im.lyricsBtn->setPresence(lyricsShown);
  if (im.lyricsAnim.moving()) invalidate();
  im.seek->fill = acc;
  im.volume->fill = acc;
  if (!Pal().highContrast && (im.glow.wide != nullptr) && im.cover->bounds().w > 20)
    im.showGlow(acc, amp, light);
  else
    H()->gfx().comp().hideGlow();
  // children: side covers dimmed, the main cover sliding in, everything else normally
  float const t = m_bounds.w < 1000 ? 0.0f : im.split.value();
  for (auto const& kid : m_kids) {
    if (!kid->visible) continue;
    Widget* w = kid.get();
    p.save();
    p.translate(w->bounds().x, w->bounds().y);
    bool const side = w == im.prevCover.get() || w == im.nextCover.get();
    if (side) {
      p.pushOpacity(0.55f * (1 - t), w->localBounds().inflated(8));
      w->paint(p);
      p.popOpacity();
    } else if (w == im.cover.get() && im.slide.value() < 0.999f) {
      float const e = im.slide.value();
      p.translate(im.slideDir * 70.0f * (1 - e), 0);
      p.pushOpacity(0.2f + 0.8f * e, w->localBounds().inflated(8));
      w->paint(p);
      p.popOpacity();
    } else if (w == im.panel.get()) {
      float const a = im.split.value();
      p.fillRound(w->localBounds(), 22, Pal().container);
      p.pushClip(w->localBounds());
      if (a < 0.999f) p.pushOpacity(std::clamp((a - 0.15f) / 0.85f, 0.0f, 1.0f), w->localBounds());
      w->paint(p);
      if (a < 0.999f) p.popOpacity();
      p.popClip();
    } else
      w->paint(p);
    p.restore();
  }
  p.restore();
  // The settled glow pulse needs no frames: the compositor animates it.
  if (im.glowPlay.moving() || im.split.moving() || im.slide.moving() || im.accT.moving())
    invalidate();
}

}  // namespace cr
