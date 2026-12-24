// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Scroll.h"

#include <algorithm>

namespace cr {

void VirtualItems::setKeys(std::vector<uint64_t> keys, bool animate, float previousScroll,
                           bool staggerRemoval) {
  if (!animate || m_bounds.w <= 0) {
    setCount(static_cast<int>(keys.size()));
    m_keys = std::move(keys);
    return;
  }
  std::unordered_map<uint64_t, std::shared_ptr<RowMotion>> old;
  for (auto const& motion : m_departing)
    if (motion->alpha.value() > 0.001f) old[motion->key] = motion;
  for (auto const& [index, row] : m_live) {
    if (static_cast<size_t>(index) >= m_keys.size()) continue;
    auto const motion =
        m_rowMotion.contains(index) ? m_rowMotion.at(index) : std::make_shared<RowMotion>();
    motion->key = m_keys[static_cast<size_t>(index)];
    motion->row = row;
    if (!m_rowMotion.contains(index)) motion->y.set(row->bounds().y);
    old[motion->key] = motion;
  }
  // Only viewport-sized widgets are retained; no full-library snapshots or delayed data changes.
  clearChildren();
  m_live.clear();
  m_pool.clear();
  m_rowMotion.clear();
  m_departing.clear();
  m_keys = std::move(keys);
  m_vTop = std::max(0.0f, m_vTop - previousScroll);
  m_count = static_cast<int>(m_keys.size());
  m_first = 0;
  m_last = -1;
  std::unordered_map<uint64_t, int> positions;
  for (int i = 0; i < m_count; ++i)
    positions[m_keys[static_cast<size_t>(i)]] = i;
  for (auto const& [key, motion] : old) {
    float const y = motion->y.value() - previousScroll;
    motion->y.set(y);
    auto const found = positions.find(key);
    if (found != positions.end()) {
      int const index = found->second;
      Rect const target = cellRect(index);
      if (target.y > m_vTop + m_vH + m_rowH || y < m_vTop - m_rowH || y > m_vTop + m_vH + m_rowH)
        continue;
      motion->y.animateTo(target.y, 240);
      motion->alpha.animateTo(1, 150);
      m_rowMotion[index] = motion;
      m_live[index] = motion->row;
      add(motion->row);
      if (bind) bind(*motion->row, index);
    } else if (y >= m_vTop - m_rowH && y <= m_vTop + m_vH + m_rowH) {
      motion->row->hover(false);
      if (H() != nullptr) H()->forget(motion->row.get());
      float const extra = staggerRemoval ? std::clamp(y / 58.0f, 0.0f, 12.0f) * 12 : 0;
      motion->y.animateTo(y - 10, 160 + extra);
      motion->alpha.animateTo(0, 130 + extra);
      m_departing.push_back(motion);
    }
  }
  m_filterEnter = true;
  invalidateLayout();
}

void VirtualItems::raise(Widget* row) {
  m_raised = row != nullptr ? row->weak_from_this() : std::weak_ptr<Widget>();
  invalidate();
}

void VirtualItems::paint(Painter& painter) {
  auto const raised = m_raised.lock();
  if (!raised && m_departing.empty() && m_rowMotion.empty()) {
    Widget::paint(painter);
    return;
  }
  auto const draw = [&](Widget& row, float alpha) {
    if (alpha <= 0.001f) return;
    Rect const b = row.bounds();
    painter.save();
    painter.translate(b.x, b.y);
    if (alpha < 0.999f) painter.pushOpacity(alpha, row.localBounds());
    row.paint(painter);
    if (alpha < 0.999f) painter.popOpacity();
    painter.restore();
  };
  for (auto const& motion : m_departing) {
    motion->row->setPosition(padding.l, motion->y.value());
    draw(*motion->row, motion->alpha.value());
  }
  float raisedAlpha = -1;  // drawn after every other row
  for (auto const& [index, row] : m_live) {
    auto const found = m_rowMotion.find(index);
    float alpha = 1;
    if (found != m_rowMotion.end()) {
      row->setPosition(padding.l, found->second->y.value());
      alpha = found->second->alpha.value();
    }
    if (row == raised)
      raisedAlpha = alpha;
    else
      draw(*row, alpha);
  }
  if (raisedAlpha >= 0) draw(*raised, raisedAlpha);
  std::erase_if(m_departing, [](auto const& row) { return row->alpha.value() <= 0.001f; });
  std::erase_if(m_rowMotion, [](auto const& entry) {
    return entry.second->y.value() == entry.second->y.target() && entry.second->alpha.value() == 1;
  });
}

}  // namespace cr
