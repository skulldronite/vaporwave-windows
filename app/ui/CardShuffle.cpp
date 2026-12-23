// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/CardShuffle.h"

#include "core/App.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace cr {
namespace {
bool DarkCards() {
  return Pal().dark;
}
Color Face(bool front = true) {
  return DarkCards() ? Rgb(front ? 0x252A33 : 0x303642) : Rgb(front ? 0xF4F6FA : 0xE9EDF5);
}
float Ease(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3 - 2 * t);
}
void Suit(Painter& p, CardSuit suit) {
  Color const ink = DarkCards() ? Rgb(0xFFFFFF) : Rgb(0x000000);
  if (suit == CardSuit::Diamond) {
    p.fillPolygon({Point{.x = 0, .y = -4.5f}, Point{.x = 3, .y = 0}, Point{.x = 0, .y = 4.5f},
                   Point{.x = -3, .y = 0}},
                  ink);
    p.fillPolygon({Point{.x = 0, .y = -2.3f}, Point{.x = 1.5f, .y = 0}, Point{.x = 0, .y = 2.3f},
                   Point{.x = -1.5f, .y = 0}},
                  Face());
    return;
  }
  if (suit == CardSuit::Club) {
    p.fillEllipse(Point{.x = 0, .y = -2.2f}, 1.9f, 1.9f, ink);
    p.fillEllipse(Point{.x = -1.7f, .y = 0.6f}, 1.9f, 1.9f, ink);
    p.fillEllipse(Point{.x = 1.7f, .y = 0.6f}, 1.9f, 1.9f, ink);
  } else {
    // A smooth heart outline, inverted for the spade's pointed crown.
    static auto const heart = [] {
      std::vector<Point> points;
      for (int i = 0; i < 48; ++i) {
        float const t = static_cast<float>(i) * 6.2831853f / 48;
        float const s = std::sin(t);
        float const y =
            13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t);
        points.push_back(Point{.x = 3.3f * s * s * s, .y = -0.25f * y - 0.6f});
      }
      return points;
    }();
    p.save();
    if (suit == CardSuit::Spade) p.scale(1, -1, 0, 0);
    p.fillPolygon(heart, ink);
    p.restore();
  }
  if (suit == CardSuit::Club || suit == CardSuit::Spade) {
    p.fillPolygon({Point{.x = -0.6f, .y = 1}, Point{.x = 0.6f, .y = 1}, Point{.x = 1.8f, .y = 4.2f},
                   Point{.x = -1.8f, .y = 4.2f}},
                  ink);
  }
}
void Card(Painter& p, float x, float y, float angle, bool front, CardSuit suit) {
  p.save();
  p.translate(x, y);
  p.rotate(angle, 0, 0);
  Rect const card{.x = -9, .y = -12, .w = 18, .h = 24};
  p.fillRound(Rect{.x = -9, .y = -10.8f, .w = 18, .h = 24}, 3, WithAlpha(Pal().text, 0.18f));
  p.gradient(card, 3,
             {{.position = 0, .color = DarkCards() ? Rgb(0x3C4350) : Rgb(0xFFFFFF)},
              {.position = 1, .color = DarkCards() ? Rgb(0x202630) : Rgb(0xE3E7EF)}},
             Point{.x = 0, .y = 0}, Point{.x = 1, .y = 1});
  p.strokeRound(card, 3, 0.75f, DarkCards() ? Rgb(0xF0F1F3) : Rgb(0x363B43));
  Rect const back{.x = -6.6f, .y = -9.6f, .w = 13.2f, .h = 19.2f};
  p.gradient(back, 1.6f,
             {{.position = 0, .color = DarkCards() ? Rgb(0x333A46) : Rgb(0xFFFFFF)},
              {.position = 1, .color = Face(front)}},
             Point{.x = 0, .y = 0}, Point{.x = 1, .y = 1});
  // Neutral decoration stays legible independently of the app accent.
  p.strokeRound(Rect{.x = -4.8f, .y = -7.8f, .w = 9.6f, .h = 15.6f}, 1, 0.6f,
                WithAlpha(DarkCards() ? Rgb(0xFFFFFF) : Rgb(0x000000), 0.52f));
  Suit(p, front ? suit : CardSuit::Diamond);
  p.restore();
}
}  // namespace

CardSuit RandomCardSuit() {
  static thread_local std::mt19937 random{std::random_device{}()};
  std::uniform_int_distribution<int> suit(0, 3);
  return static_cast<CardSuit>(suit(random));
}

void DrawCardShuffle(Painter& painter, Point center, float size, float progress, CardSuit current,
                     CardSuit next) {
  painter.save();
  painter.translate(center.x, center.y);
  painter.scale(size / 34, size / 34, 0, 0);
  painter.fillEllipse(Point{.x = 0, .y = 13.5f}, 12, 1.8f, WithAlpha(Rgb(0x08162D), 0.18f));
  Card(painter, -3, 1.2f, -15, false, CardSuit::Diamond);
  Card(painter, -1, 0.4f, -5, false, CardSuit::Diamond);
  if (progress <= 0 || progress >= 1) {
    Card(painter, 1, 0.4f, 5, false, CardSuit::Diamond);
    Card(painter, 3, 1.2f, 15, true, progress >= 1 ? next : current);
  } else {
    // Pull a middle card out to the left, then deal it onto the top of the deck.
    // Its new suit starts hidden behind the existing front card.
    bool const onTop = progress >= 0.4f;
    float const out = Ease(progress / 0.4f);
    float const land = Ease((progress - 0.4f) / 0.6f);
    float const x = onTop ? -9 + 12 * land : 1 - 10 * out;
    float const y = onTop ? -1.6f + 2.8f * land : 0.4f - 2 * out;
    float const angle = onTop ? -12 + 27 * land : 5 - 17 * out;
    auto const oldFront = [&] {
      Card(painter, 3 - 2 * land, 1.2f - 0.8f * land, 15 - 10 * land, true, current);
    };
    if (onTop) oldFront();
    Card(painter, x, y, angle, true, next);
    if (!onTop) oldFront();
  }
  painter.restore();
}
}  // namespace cr
