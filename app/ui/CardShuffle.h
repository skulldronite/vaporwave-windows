#pragma once
#include "ui/WidgetPrimitives.h"

namespace cr {
enum class CardSuit { Diamond, Heart, Club, Spade };
CardSuit RandomCardSuit();
// A fanned deck at rest; progress 0..1 deals a middle card onto the top.
void DrawCardShuffle(Painter& painter, Point center, float size, float progress,
                     CardSuit current, CardSuit next);
}  // namespace cr
