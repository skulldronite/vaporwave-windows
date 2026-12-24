// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// VirtualItems: the reusable rows and cards of long lists.
#include "ui/Scroll.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace cr {

namespace {
void RetireInput(Widget* row) {
  if (H() == nullptr) return;
  row->pointer(PointerEvent{.type = PointerEvent::Leave});
  for (auto const* focus = H()->focus(); focus != nullptr; focus = focus->parent())
    if (focus == row) {
      H()->setFocus(nullptr);
      break;
    }
  row->resetInteraction();
  H()->forget(row);
  for (auto const& child : row->children())
    RetireInput(child.get());
}
}  // namespace

void VirtualItems::setCount(int n) {
  m_keys.clear();
  m_rowMotion.clear();
  m_departing.clear();
  m_filterEnter = false;
  m_count = std::max(0, n);
  std::ranges::transform(m_live, std::back_inserter(m_pool),
                         [](const auto& item) { return item.second; });
  for (const auto& w : m_pool) {
    RetireInput(w.get());
    w->setParentRaw(nullptr);
    std::erase(m_kids, w);
  }
  m_live.clear();
  m_first = 0;
  m_last = -1;
  invalidateLayout();
}

void VirtualItems::computeLayout(float availableWidth) {
  float const w = std::max(1.0f, availableWidth - padding.l - padding.r);
  if (grid) {
    m_cols = std::max(1, static_cast<int>(std::floor((w + gapX) / (cellWidth + gapX))));
    m_cellW = (w - gapX * static_cast<float>(m_cols - 1)) / static_cast<float>(m_cols);
  } else {
    m_cols = 1;
    m_cellW = w;
  }
  if (cellHeight) itemHeight = cellHeight(m_cellW);
  m_rowH = itemHeight + gapY;
  int const rows = m_count / m_cols + (m_count % m_cols != 0 ? 1 : 0);
  m_totalH = rows > 0 ? static_cast<float>(rows) * m_rowH - gapY : 0;
  m_totalH += padding.t + padding.b;
  m_offsets.clear();
  m_heights.clear();
  if (!grid && itemScale) {
    float y = padding.t;
    float trailingGap = 0;
    for (int i = 0; i < m_count; ++i) {
      float const scale = std::clamp(itemScale(i), 0.0f, 1.0f);
      m_offsets.push_back(y);
      m_heights.push_back(itemHeight * scale);
      trailingGap = gapY * scale;
      y += m_heights.back() + trailingGap;
    }
    m_offsets.push_back(y);
    m_totalH = y - trailingGap + padding.b;
  }
}

Rect VirtualItems::cellRect(int index) const {
  if (!m_heights.empty())
    return Rect{.x = padding.l,
                .y = m_offsets[static_cast<size_t>(index)],
                .w = m_cellW,
                .h = m_heights[static_cast<size_t>(index)]};
  const int row = index / m_cols, col = index % m_cols;
  return Rect{.x = padding.l + static_cast<float>(col) * (m_cellW + gapX),
              .y = padding.t + static_cast<float>(row) * m_rowH,
              .w = m_cellW,
              .h = itemHeight};
}

Size VirtualItems::measure(Size avail) {
  computeLayout(avail.w);
  return Size{.w = avail.w, .h = m_totalH};
}

void VirtualItems::arrange(Rect r) {
  bool const widthChanged = std::fabs(r.w - m_bounds.w) > 0.5f;
  bool const wasVariable = !m_offsets.empty();
  m_bounds = r;
  computeLayout(r.w);
  if (widthChanged || wasVariable || !m_offsets.empty()) {
    for (auto const& kv : m_live)
      kv.second->arrange(cellRect(kv.first));
    m_first = 0;
    m_last = -1;
  }
  realize();
}

int VirtualItems::indexAtOffset(float offset) const {
  if (!m_offsets.empty()) {
    auto const end = std::ranges::upper_bound(m_offsets, offset);
    return std::clamp(static_cast<int>(end - m_offsets.begin()) - 1, 0, std::max(0, m_count - 1));
  }
  return std::max(0, static_cast<int>(std::floor((offset - padding.t) / std::max(1.0f, m_rowH)))) *
         m_cols;
}

void VirtualItems::setViewport(float top, float viewHeight) {
  if (top == m_vTop && viewHeight == m_vH) return;
  m_vTop = top;
  m_vH = viewHeight;
  realize();
}

Widget* VirtualItems::realized(int index) {
  auto const it = m_live.find(index);
  return it == m_live.end() ? nullptr : it->second.get();
}

void VirtualItems::rebind() {
  for (auto const& kv : m_live)
    if (bind) bind(*kv.second, kv.first);
  invalidate();
}

void VirtualItems::realize() {
  if (!create || m_count <= 0 || m_rowH <= 0) {
    return;
  }
  int const rowFirst = std::max(0, indexAtOffset(m_vTop) / m_cols - 1);
  int const rowLast = indexAtOffset(m_vTop + m_vH) / m_cols + 1;
  const int first = rowFirst * m_cols, last = std::min(m_count - 1, (rowLast + 1) * m_cols - 1);
  if (first == m_first && last == m_last) return;
  // retire what scrolled away
  for (auto it = m_live.begin(); it != m_live.end();) {
    if (it->first < first || it->first > last) {
      std::shared_ptr<Widget> const w = it->second;
      // A queue grip or slider can remain captured while its row moves outside
      // the viewport. Do not recycle that row into a different track mid-drag.
      bool captured = false;
      if ((H() != nullptr) && GetCapture() == H()->hwnd())
        for (auto const* focus = H()->focus(); focus != nullptr; focus = focus->parent())
          if (focus == w.get()) {
            captured = true;
            break;
          }
      if (captured) {
        ++it;
        continue;
      }
      RetireInput(w.get());
      w->setParentRaw(nullptr);
      std::erase(m_kids, w);
      m_rowMotion.erase(it->first);
      m_pool.push_back(w);
      it = m_live.erase(it);
    } else
      ++it;
  }
  // bring in what scrolled into view
  for (int i = first; i <= last; ++i) {
    if (m_live.contains(i)) continue;
    std::shared_ptr<Widget> w;
    if (!m_pool.empty()) {
      w = m_pool.back();
      m_pool.pop_back();
    } else
      w = create();
    w->setParentRaw(this);
    m_kids.push_back(w);
    m_live[i] = w;
    w->arrange(cellRect(i));
    if (bind) bind(*w, i);
    if (m_filterEnter && static_cast<size_t>(i) < m_keys.size()) {
      auto const motion = std::make_shared<RowMotion>();
      motion->key = m_keys[static_cast<size_t>(i)];
      motion->row = w;
      motion->y.set(cellRect(i).y + 12);
      motion->y.animateTo(cellRect(i).y, 240);
      motion->alpha.set(0);
      motion->alpha.animateTo(1, 190);
      m_rowMotion[i] = motion;
    }
  }
  m_filterEnter = false;
  m_first = first;
  m_last = last;
  invalidate();
}

Widget* VirtualItems::hitTest(Point local) {
  if (!visible || !localBounds().contains(local)) return nullptr;
  const float hx = grid ? gapX / 2 : 0, hy = gapY / 2 + 0.5f;
  for (auto& [idx, k] : m_live) {
    if (!k->visible) continue;
    Rect const b = k->bounds();
    if (local.x < b.x - hx || local.x >= b.x + b.w + hx || local.y < b.y - hy ||
        local.y >= b.y + b.h + hy)
      continue;
    // (a cell with no size must not give clamp a low bound above its high bound)
    Point const in{.x = std::clamp(local.x, b.x, std::max(b.x, b.x + b.w - 0.01f)) - b.x,
                   .y = std::clamp(local.y, b.y, std::max(b.y, b.y + b.h - 0.01f)) - b.y};
    if (Widget* h = k->hitTest(in)) return h;
    return k.get();
  }
  return this;
}
}  // namespace cr
