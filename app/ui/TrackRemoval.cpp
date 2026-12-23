// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/TrackList.h"

#include <algorithm>

namespace cr {
float TrackList::removalProgress(vw::TrackId id) const {
  auto const it = m_removing.find(id);
  if (it == m_removing.end()) return 0;
  float const progress =
      static_cast<float>(std::clamp((FrameTimeMs() - it->second) / TrackRow::kRemovalMs, 0.0, 1.0));
  return EaseFastOutSlowIn(progress);
}

bool TrackList::isRemoving(vw::TrackId id) const {
  return m_removing.contains(id);
}

void TrackList::syncRemovalLayout() {
  if (m_removing.empty())
    m_items->itemScale = {};
  else
    m_items->itemScale = [this](int position) {
      if (!Ctl().snap || position < 0 || std::cmp_greater_equal(position, m_idx.size()))
        return 1.0f;
      int const index = m_idx[static_cast<size_t>(position)];
      auto const id = Ctl().snap->tracks[static_cast<size_t>(index)].id;
      return 1 - removalProgress(id);
    };
  m_items->rebind();
  invalidateLayout();
}

void TrackList::beginRemoval(vw::TrackId id) {
  if (m_album || m_removing.contains(id)) return;
  m_removing[id] = NowMs();
  for (size_t pos = 0; pos < m_idx.size(); ++pos) {
    if (!Ctl().snap || Ctl().snap->tracks[static_cast<size_t>(m_idx[pos])].id != id) continue;
    Widget const* const row = m_items->realized(static_cast<int>(pos));
    if (row != nullptr) {
      for (auto const* focus = H()->focus(); focus != nullptr; focus = focus->parent()) {
        if (focus == row) {
          H()->setFocus(nullptr);
          break;
        }
      }
    }
  }
  syncRemovalLayout();
}

bool TrackList::finishRemovals() {
  double const now = NowMs();
  auto const removed = std::erase_if(m_removing, [&](const auto& entry) {
    return now - entry.second >= TrackRow::kRemovalMs || Ctl().user.isFavourite(entry.first);
  });
  if (removed == 0) return false;
  syncRemovalLayout();
  return true;
}

void TrackList::paint(Painter& painter) {
  ScrollView::paint(painter);
  if (!m_removing.empty()) invalidateLayout();
}
void TrackList::arrange(Rect rect) {
  ScrollView::arrange(rect);
  if (m_restoreFocusId == 0 || !Ctl().snap) return;
  auto const at = std::ranges::find_if(m_idx, [&](int const index) {
    return Ctl().snap->tracks[static_cast<size_t>(index)].id == m_restoreFocusId;
  });
  if (at != m_idx.end()) {
    if (auto* row = m_items->realized(static_cast<int>(at - m_idx.begin()));
        (row != nullptr) && row->a11y.enabled)
      H()->setFocus(row);
  }
  m_restoreFocusId = 0;
}

}  // namespace cr
