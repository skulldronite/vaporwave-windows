// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Moving a song in the queue: the others make room while it is held, then everything settles.
#include "core/App.h"
#include "ui/NowPlayingInternal.h"

#include <algorithm>
#include <cmath>

namespace cr {

using namespace now_playing_detail;

void NowPlayingView::Impl::queueDrag(int from, float dy, bool drop) {
  float const step = qItems->itemHeight + qItems->gapY;
  int const count = queueCount();
  int const to =
      std::clamp(from + static_cast<int>(std::lround(dy / step)), 0, std::max(0, count - 1));
  auto const rowAt = [this](int index) { return dynamic_cast<QueueRow*>(qItems->realized(index)); };
  qItems->raise(qItems->realized(from));
  if (!drop || to == from) {
    for (int i = 0; i < count; ++i) {
      auto* const row = rowAt(i);
      if (row == nullptr || i == from) continue;
      float distance = 0;
      if (i > from && i <= to) distance = -step;
      if (i < from && i >= to) distance = step;
      row->shiftTo(distance);
    }
    if (!drop) return;
    if (auto* const row = rowAt(from)) {  // dropped where it started: glide back
      row->release();
      row->settle();
    }
    return;
  }
  for (int i = 0; i < count; ++i)
    if (auto* const row = rowAt(i)) row->commitOffset();
  Ctl().queue.move(from, to);
  ++Ctl().queueSerial;
  animateQueueRemoval = true;  // the same sliding motion as a removal
  updateQueue();
  if (auto* const row = rowAt(to)) row->settle();
}

}  // namespace cr
