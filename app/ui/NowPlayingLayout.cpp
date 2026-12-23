// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/DefaultArt.h"
#include "ui/MatIcons.h"
#include "ui/NowPlayingInternal.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>

namespace cr {

using namespace now_playing_detail;

// geometry
void NowPlayingView::arrange(Rect r) {
  m_bounds = r;
  m_baseY = r.y;
  m_height = r.h;
  m->geomDirty = true;
  m->place();
  // keep the slide position
  setPosition(r.x, m_baseY + (1 - openness()) * m_height);
}

void NowPlayingView::Impl::place() {
  geomDirty = false;
  const float W = np.m_bounds.w, bodyHeight = np.m_bounds.h;
  if (W < 10 || bodyHeight < 10) return;
  bool const narrow = W < 1000;
  float const t = narrow ? 0.0f : split.value();
  float const colW = W / (1.0f + 1.15f * t);
  float const padX = narrow ? 28.0f : 36.0f;
  float const wArt = std::max(100.0f, colW - 2 * padX);

  float const extra = std::clamp((bodyHeight - 760.0f) * 0.12f, 0.0f, 52.0f);
  float const artH = std::clamp(bodyHeight - 366.0f - extra, 150.0f, 652.0f);
  float const group = artH + 271.0f + extra;
  float const y0 = std::max(60.0f, (bodyHeight - group) / 2);
  artSlot = Rect{.x = padX, .y = y0, .w = wArt, .h = artH};

  // the carousel
  const float sideRatio = 0.70f, minGap = 36;
  float const cap = std::min(artH - 12.0f, 640.0f);
  float const withSides = std::min(cap, (wArt - 24 - 2 * minGap) / (1 + 2 * sideRatio));
  float const plain = std::min(cap, wArt - 24);
  float const s = std::round(std::max(120.0f, withSides + (plain - withSides) * t));
  float side = s * sideRatio;
  float const nearest = s * 0.5f + side * 0.5f + minGap;
  float const farthest = wArt * 0.5f - side * 0.5f - 12.0f;
  float dx = std::clamp(
      s * 0.5f + side * 0.5f + minGap + (wArt - s * (1 + 2 * sideRatio) - 2 * minGap) * 0.16f,
      nearest, std::max(nearest, farthest));
  carS = s;
  carDx = dx;
  carSide = side;
  if (!split.moving()) loadCover();
  const float cx = std::round(padX + wArt / 2), cy = std::round(y0 + artH / 2);
  side = std::round(side);
  dx = std::round(dx);
  cover->arrange(Rect{.x = cx - s / 2, .y = cy - s / 2, .w = s, .h = s});
  prevCover->arrange(Rect{.x = cx - dx - side / 2, .y = cy - side / 2, .w = side, .h = side});
  nextCover->arrange(Rect{.x = cx + dx - side / 2, .y = cy - side / 2, .w = side, .h = side});
  prevCover->visible = hasPrev && t < 0.99f;
  nextCover->visible = hasNext && t < 0.99f;

  // names, seek, transport, bottom row (centred in the column)
  float const colCx = padX + wArt / 2;
  float y = y0 + artH + 38 + extra;  // room under the cover for its glow
  title->arrange(Rect{.x = padX, .y = y, .w = wArt, .h = 36});
  sub->arrange(Rect{.x = padX, .y = y + 38, .w = wArt, .h = 22});
  y += 58 + 12;
  const float sw = std::min(780.0f, wArt), sx = colCx - sw / 2;
  pos->arrange(Rect{.x = sx, .y = y + 7, .w = 40, .h = 16});
  seek->arrange(Rect{.x = sx + 48, .y = y + 3, .w = std::max(40.0f, sw - 96), .h = 24});
  dur->arrange(Rect{.x = sx + sw - 40, .y = y + 7, .w = 40, .h = 16});
  y += 30 + 8;
  float const tw = std::min(560.0f, wArt);
  float const cell = (tw - 68) / 6;
  float const tx = colCx - tw / 2;
  struct B {
    std::shared_ptr<IconButton> w;
    float size = 0;
  };
  B const row[] = {{.w = shuffle, .size = 44}, {.w = prev, .size = 48}, {.w = back5, .size = 44},
                   {.w = play, .size = 68},    {.w = fwd5, .size = 44}, {.w = next, .size = 48},
                   {.w = repeat, .size = 44}};
  float const xs[] = {tx + cell / 2,
                      tx + cell * 1.5f,
                      tx + cell * 2.5f,
                      tx + cell * 3 + 34,
                      tx + cell * 3 + 68 + cell / 2,
                      tx + cell * 4 + 68 + cell / 2,
                      tx + cell * 5 + 68 + cell / 2};
  for (int i = 0; i < 7; ++i)
    row[i].w->arrange(Rect{.x = xs[i] - row[i].size / 2,
                           .y = y + (68 - row[i].size) / 2,
                           .w = row[i].size,
                           .h = row[i].size});
  y += 68 + 15;
  // the bottom row sits on the same columns as the transport row above it: add under shuffle,
  // lyrics under previous, tempo / heart / tempo under back 5 s / play / forward 5 s;
  // mute + volume end at the
  // repeat button's right edge; every icon centred on one line
  float yc = y + 23;
  auto const put = [&](Widget& w, float cx, float size) {
    w.arrange(Rect{.x = cx - size / 2, .y = yc - size / 2, .w = size, .h = size});
  };
  put(*addPl, xs[0], 44);
  put(*lyricsBtn, xs[1], 44);
  slowed->arrange(Rect{.x = xs[2] - 22, .y = yc - 20, .w = 44, .h = 40});
  put(*heart, xs[3], 46);
  nightcore->arrange(Rect{.x = xs[4] - 22, .y = yc - 20, .w = 44, .h = 40});
  float const vr = xs[6] + 22;
  volume->arrange(Rect{.x = vr - 96, .y = yc - 12, .w = 96, .h = 24});
  put(*mute, vr - 96 - 22, 40);

  closeBtn->arrange(Rect{.x = 20, .y = 14, .w = 48, .h = 48});
  infoBtn->arrange(Rect{.x = W - 24 - 140, .y = 16, .w = 44, .h = 44});
  panelBtn->arrange(Rect{.x = W - 24 - 92, .y = 16, .w = 44, .h = 44});

  fxBtn->arrange(Rect{.x = W - 24 - 44, .y = 16, .w = 44, .h = 44});

  // the panel: to the right of the column (or over the covers when the window is narrow)
  if (narrow)
    panelRect =
        Rect{.x = 16, .y = 70, .w = W - 32, .h = std::max(120.0f, y0 + artH + extra + 10 - 70)};
  else
    panelRect = Rect{.x = colW,
                     .y = 64,
                     .w = std::max(200.0f, W * 1.15f / 2.15f - 32),
                     .h = bodyHeight - 64 - 18};
  panel->arrange(panelRect);
  const float pw = panelRect.w, ph = panelRect.h;
  float const lyric = headerLyrics.value(), queue = 1 - lyric;
  headerLast = lyric;
  auto const titleSize = panelTitle->desired({.w = pw - 96, .h = 34});
  float const titleWidth = titleSize.w;
  panelTitle->visible = queue > 0.001f;
  panelTitle->setPresence(queue);
  panelTitle->arrange(
      {.x = 20 - 6 * lyric, .y = 14 + (34 - titleSize.h) / 2, .w = titleWidth, .h = titleSize.h});
  bool const wrapHeader =
      destination->visible && 20 + titleWidth + 12 + PanelDestination::lyricsWidth() + 62 > pw;
  float const queueX = wrapHeader ? 16 : 20 + titleWidth + 12;
  float const destinationX = queueX + (16 - queueX) * lyric;
  destination->arrange({.x = destinationX,
                        .y = 14 + (wrapHeader ? 40 * queue : 0),
                        .w = std::min(destination->desired({.w = pw, .h = 34}).w,
                                      std::max(34.0f, pw - destinationX - 62)),
                        .h = 34});
  clear->visible = queue > 0.001f;
  clear->setPresence(queue);
  clear->arrange({.x = pw - 50, .y = 14 - 5 * lyric, .w = 34, .h = 34});
  float const bodyTop = 60 + (wrapHeader ? 40 * queue : 0);
  Rect const body{.x = 4, .y = bodyTop, .w = pw - 8, .h = std::max(40.0f, ph - bodyTop - 6)};
  if (lyScroll->bounds().w != body.w || lyScroll->bounds().h != body.h) lastLine = -2;
  qScroll->arrange(body);
  lyScroll->arrange(body);
  plainScroll->arrange(body);
  lyricsNone->arrange(body);
}

}  // namespace cr
