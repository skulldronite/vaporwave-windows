// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// FoldGrid: sections that sit in one column when narrow and fold into two when the window is wide.
#include "ui/Panels.h"

#include <algorithm>
#include <cmath>

namespace cr {

namespace {
struct Placed {
  Widget* kid;
  Rect rect;
  int column = 0;  // 0 or 1; -1 for a full-width section
};
}  // namespace

float FoldGrid::layoutFor(float w, bool place) {
  bool const two = w >= minTwoColumn;
  float const colW = two ? (w - gap) / 2 : std::min(w, singleMax);
  float equalHeight = 0;
  if (two && equalColumnHeights)
    for (size_t i = 0; i < m_kids.size(); ++i)
      if (m_kids[i]->visible && (i >= m_span.size() || !m_span[i]))
        equalHeight = std::max(equalHeight, m_kids[i]->desired(Size{.w = colW, .h = 1e6f}).h);
  float const ox = (w - (two ? w : colW)) / 2;  // the block sits in the middle while narrow
  std::vector<Placed> placed;
  float y[2] = {0, 0};
  size_t segment = 0;  // the first section after the last full-width one

  // The two columns of a segment end at the same height: the shorter one's sections share what is
  // missing, so there is no ragged gap at the bottom.
  auto const balance = [&] {
    if (!two || !balanceColumns) return;
    int const shorter = y[0] < y[1] ? 0 : 1;
    float const missing = std::abs(y[0] - y[1]);
    auto const first = placed.begin() + static_cast<std::ptrdiff_t>(segment);
    auto const cards =
        std::count_if(first, placed.end(), [&](auto const& p) { return p.column == shorter; });
    if (missing < 0.5f || cards == 0) return;
    float const share = missing / static_cast<float>(cards);
    bool const targeted = std::any_of(first, placed.end(), [&](auto const& p) {
      return p.column == shorter && p.kid == balanceTarget;
    });
    float shift = 0;
    for (size_t i = segment; i < placed.size(); ++i) {
      if (placed[i].column != shorter) continue;
      placed[i].rect.y += shift;
      float grow = share;
      if (targeted) grow = placed[i].kid == balanceTarget ? missing : 0;
      placed[i].rect.h += grow;
      shift += grow;
    }
    y[shorter] += missing;
  };

  for (size_t i = 0; i < m_kids.size(); ++i) {
    Widget* k = m_kids[i].get();
    if (!k->visible) continue;
    bool const full = two && i < m_span.size() && m_span[i];
    float const cw = full ? w : colW;
    float h = k->desired(Size{.w = cw, .h = 1e6f}).h;
    if (two && equalColumnHeights && !full) h = equalHeight;
    if (full) {
      balance();
      float const top = std::max(y[0], y[1]);
      placed.push_back(
          Placed{.kid = k, .rect = Rect{.x = ox, .y = top, .w = w, .h = h}, .column = -1});
      y[0] = y[1] = top + h + gap;
      segment = placed.size();
      continue;
    }
    int c = 0;
    if (two) {
      c = y[0] > y[1] ? 1 : 0;
      int const preferred = i < m_columns.size() ? m_columns[i] : -1;
      if (preferred >= 0) c = std::clamp(preferred, 0, 1);
    }
    placed.push_back(
        Placed{.kid = k,
               .rect = Rect{.x = ox + (c == 0 ? 0.0f : colW + gap), .y = y[c], .w = colW, .h = h},
               .column = c});
    y[c] += h + gap;
  }
  balance();
  if (place)
    for (auto const& p : placed)
      p.kid->arrange(p.rect);
  return std::max(0.0f, std::max(y[0], y[1]) - gap);
}

}  // namespace cr
