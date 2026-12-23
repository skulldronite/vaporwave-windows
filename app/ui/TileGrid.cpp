// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TileGrid.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace cr {

float TileGrid::flow(float w, bool place) {
  int const fit = static_cast<int>((w + hGap) / (minColumnWidth + hGap));
  int const columns = std::clamp(fit, 1, std::max(1, maxColumns));
  float const gaps = hGap * static_cast<float>(columns - 1);
  float const columnWidth = (w - gaps) / static_cast<float>(columns);
  std::vector<Widget*> row;
  float y = 0;
  auto const finishRow = [&] {
    float height = 0;
    std::vector<float> heights;
    for (Widget* kid : row) {
      heights.push_back(kid->desired(Size{.w = columnWidth, .h = 1e6f}).h);
      height = std::max(height, heights.back());
    }
    if (place)
      for (size_t i = 0; i < row.size(); ++i)
        row[i]->arrange(Rect{.x = static_cast<float>(i) * (columnWidth + hGap),
                             .y = y,
                             .w = columnWidth,
                             .h = height});
    y += height + vGap;
    row.clear();
  };
  for (auto const& kid : m_kids) {
    if (!kid->visible) continue;
    row.push_back(kid.get());
    if (std::cmp_equal(row.size(), columns)) finishRow();
  }
  if (!row.empty()) finishRow();
  return std::max(0.0f, y - vGap);
}

}  // namespace cr
