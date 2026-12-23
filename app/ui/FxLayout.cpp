// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/FxLayout.h"

#include "util/I18n.h"

#include <algorithm>
#include <numeric>
#include <utility>

namespace cr {

void FxLayout::arrange(Rect r) {
  // Height never selects a different control density: growing a window only grows the spectrum.
  bool const compact = r.w < 950;
  float const sideInset = compact ? 16.0f : 28.0f;
  page->column->padding = Insets(sideInset, 0, sideInset, 16);
  page->fold->gap = compact ? 12.0f : 16.0f;
  // A permanently reserved scrollbar gutter avoids a wrap/overflow feedback loop.
  float const contentWidth = std::min(std::max(0.0f, r.w - 12), page->column->maxWidth);
  float const cardWidth = (contentWidth - 2 * sideInset - page->fold->gap) / 2;
  float const inset = compact ? 12.0f : 22.0f;
  for (auto* card : {tempoCard, eqCard}) {
    card->padding = compact ? Insets(12) : Insets(22, 18, 22, 20);
    card->spacing = compact ? 10.0f : 18.0f;
  }
  visualCard->padding = compact ? Insets(12, 10) : Insets(22, 18, 22, 14);
  for (auto* row : {tempo, pitch}) {
    row->children()[1]->height = compact ? 20.0f : 24.0f;
    row->spacing = compact ? 4.0f : 6.0f;
  }
  tempoRow->rowHeight = compact ? 32.0f : 40.0f;
  for (auto const& button : *tempoButtons)
    button->setCompact(compact);
  float const labelWidth = (cardWidth - 2 * inset) / static_cast<float>(bars->size());
  for (size_t i = 0; i < bars->size(); ++i) {
    (*bars)[i]->height = compact ? 80.0f : 132.0f;
    (*bars)[i]->width = std::min(28.0f, labelWidth);
    (*values)[i]->width = (*frequencies)[i]->width = labelWidth;
    (*values)[i]->style.size = compact ? 10.0f : 12.0f;
    (*frequencies)[i]->style.size = compact ? 9.5f : 11.5f;
  }
  Size const available{.w = cardWidth, .h = 1e6f};
  float const spare =
      std::max(0.0f, tempoCard->desired(available).h - eqCard->desired(available).h);
  for (auto const& bar : *bars)
    bar->height += spare;
  spectrum->height = 120;
  float const minimum = page->column->desired(Size{.w = contentWidth, .h = 1e6f}).h;
  spectrum->height += std::max(0.0f, r.h - minimum);
  page->scroll->arrange(Rect{.w = r.w, .h = r.h});
}

FxEqHeader::FxEqHeader(std::shared_ptr<WrapRow> presets, std::shared_ptr<Switch> toggle)
    : m_title(SectionHead(L"\xE9E9", Tr(L"Equaliser"))),
      m_presets(std::move(presets)),
      m_toggle(std::move(toggle)) {
  add(m_title);
  add(m_presets);
  add(m_toggle);
}

float FxEqHeader::presetWidth() const {
  float const total = std::accumulate(m_presets->children().begin(), m_presets->children().end(),
                                      0.0f, [](float sum, auto const& child) {
                                        return sum + child->desired(Size{.w = 1e6f, .h = 32}).w;
                                      });
  return total + m_presets->hGap * static_cast<float>(m_presets->children().size() - 1);
}

bool FxEqHeader::inlinePresets(float availableWidth) const {
  return availableWidth >= m_title->desired(Size{.w = availableWidth, .h = 32}).w + presetWidth() +
                               m_toggle->desired(Size{.w = availableWidth, .h = 32}).w + 24;
}

Size FxEqHeader::measure(Size avail) {
  float const requiredHeight =
      inlinePresets(avail.w) ? 32.0f : 40.0f + m_presets->desired(Size{.w = avail.w, .h = 1e6f}).h;
  return Size{.w = avail.w, .h = requiredHeight};
}

void FxEqHeader::arrange(Rect r) {
  m_bounds = r;
  float const titleWidth = m_title->desired(Size{.w = r.w, .h = 32}).w;
  Size const toggle = m_toggle->desired(Size{.w = r.w, .h = 32});
  m_title->arrange(Rect{.w = titleWidth, .h = 32});
  m_toggle->arrange(
      Rect{.x = r.w - toggle.w, .y = (32 - toggle.h) / 2, .w = toggle.w, .h = toggle.h});
  if (inlinePresets(r.w)) {
    float const room = r.w - titleWidth - toggle.w;
    float const presetsWidth = presetWidth();
    m_presets->arrange(
        Rect{.x = titleWidth + (room - presetsWidth) / 2, .w = presetsWidth, .h = 32});
  } else {
    m_presets->arrange(Rect{.y = 40, .w = r.w, .h = r.h - 40});
  }
}

}  // namespace cr
