// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SyncedLyrics.h"

#include "util/I18n.h"

#include <algorithm>
#include <utility>

namespace cr {
namespace {
TextStyle LyricStyle() {
  TextStyle style;
  style.size = 28;
  style.weight = 650;
  style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  style.trim = false;
  return style;
}
class LyricLine : public Widget {
 public:
  LyricLine() {
    focusable = true;
    a11y.role = Role::Button;
    a11y.description = Tr(L"Seek to this lyric");
  }
  void bind(std::wstring text, bool active, std::function<void()> seek) {
    m_text = text.empty() ? L"♪" : std::move(text);
    m_active.set(active ? 1.0f : 0.0f);
    m_seek = std::move(seek);
    m_pressed = false;
    m_hover.set(0);
    a11y.name = m_text;
    invalidate();
  }
  void setActive(bool active) {
    float const target = active ? 1.0f : 0.0f;
    if (m_active.target() != target) m_active.animateTo(target, 320);
    invalidate();
  }
  void paint(Painter& painter) override {
    Rect const rect = localBounds();
    float const active = m_active.value();
    painter.fillRound(rect, 12, WithAlpha(Pal().hover, Pal().hover.a * m_hover.value()));
    auto const layout = painter.text().layout(m_text, LyricStyle(), std::max(1.0f, rect.w - 36));
    Color const selected = Pal().dark && !Pal().highContrast ? Rgb(0xFFFFFF) : Pal().text;
    Color const ink = Mix(WithAlpha(Pal().text, 0.42f), selected, active);
    if (layout != nullptr) {
      DWRITE_TEXT_METRICS metrics{};
      layout->GetMetrics(&metrics);
      float const scale = (23.0f + 5.0f * active) / 28.0f;
      painter.save();
      painter.scale(scale, scale, rect.w / 2, rect.h / 2);
      painter.drawText(layout.Get(), Point{.x = 18, .y = (rect.h - metrics.height) / 2}, ink);
      painter.restore();
    }
    if (H()->focus() == this && H()->focusVisible())
      painter.strokeRound(rect, 12, 2, Pal().primary);
  }
  bool pointer(const PointerEvent& event) override {
    if (event.type == PointerEvent::Down && event.button == 1) {
      H()->setFocus(this);
      m_pressed = true;
      return true;
    }
    if (event.type == PointerEvent::Up && event.button == 1 && m_pressed) {
      m_pressed = false;
      if (localBounds().contains(event.pos)) invoke();
      return true;
    }
    if (event.type == PointerEvent::Leave) m_pressed = false;
    return false;
  }
  bool key(const KeyEvent& event) override {
    if (event.vk != VK_RETURN && event.vk != VK_SPACE) return false;
    invoke();
    return true;
  }
  void hover(bool on) override {
    m_hover.animateTo(on ? 1.0f : 0.0f, 180);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    if (!on) m_pressed = false;
    invalidate();
  }
  void focusChanged(bool) override { invalidate(); }
  bool invokable() const override { return static_cast<bool>(m_seek); }
  void invoke() override {
    if (m_seek) m_seek();
  }

 private:
  std::wstring m_text;
  std::function<void()> m_seek;
  AnimatedFloat m_active{0}, m_hover{0};
  bool m_pressed = false;
};
}  // namespace

void SyncedLyrics::releaseRows() {
  for (auto const& [index, row] : m_live) {
    (void)index;
    if (H()->focus() == row.get()) H()->setFocus(nullptr);
    row->setParentRaw(nullptr);
    m_pool.push_back(row);
  }
  m_live.clear();
  m_kids.clear();
}
void SyncedLyrics::setLines(std::vector<std::wstring> lines) {
  releaseRows();
  m_lines = std::move(lines);
  m_active = -1;
  m_width = -1;
  m_offsets.clear();
  invalidateLayout();
}
void SyncedLyrics::compute(float availableWidth) {
  if (availableWidth == m_width) return;
  m_width = availableWidth;
  m_offsets.clear();
  float offset = 90;
  m_offsets.push_back(offset);
  for (auto const& line : m_lines) {
    auto const metrics = H()->text().measure(line.empty() ? L"♪" : line, LyricStyle(),
                                             std::max(1.0f, availableWidth - 76));
    offset += std::max(48.0f, metrics.height + 18);
    m_offsets.push_back(offset);
  }
  m_total = offset + 160;
}
Size SyncedLyrics::measure(Size avail) {
  compute(avail.w);
  return Size{.w = avail.w, .h = m_total};
}
void SyncedLyrics::arrange(Rect rect) {
  m_bounds = rect;
  compute(rect.w);
  realize();
}
void SyncedLyrics::setViewport(float top, float viewHeight) {
  m_top = top;
  m_viewHeight = viewHeight;
  realize();
}
void SyncedLyrics::setActive(int index) {
  if (index == m_active) return;
  m_active = index;
  for (auto const& [position, row] : m_live)
    dynamic_cast<LyricLine&>(*row).setActive(position == index);
}
float SyncedLyrics::centreFor(int index) const {
  if (index < 0 || static_cast<size_t>(index) + 1 >= m_offsets.size()) return 0;
  auto const position = static_cast<size_t>(index);
  return (m_offsets[position] + m_offsets[position + 1]) / 2;
}
void SyncedLyrics::realize() {
  if (m_offsets.size() != m_lines.size() + 1) return;
  auto const firstOffset = std::ranges::upper_bound(m_offsets, m_top);
  auto const lastOffset = std::ranges::lower_bound(m_offsets, m_top + m_viewHeight);
  int const count = static_cast<int>(m_lines.size());
  int const first = std::clamp(static_cast<int>(firstOffset - m_offsets.begin()) - 2, 0, count);
  int const last = std::clamp(static_cast<int>(lastOffset - m_offsets.begin()) + 1, first, count);
  for (auto it = m_live.begin(); it != m_live.end();) {
    if (it->first >= first && it->first < last) {
      ++it;
      continue;
    }
    if (H()->focus() == it->second.get()) H()->setFocus(nullptr);
    it->second->setParentRaw(nullptr);
    m_pool.push_back(it->second);
    it = m_live.erase(it);
  }
  for (int index = first; index < last; ++index) {
    auto found = m_live.find(index);
    if (found == m_live.end()) {
      std::shared_ptr<Widget> row;
      if (m_pool.empty())
        row = std::make_shared<LyricLine>();
      else {
        row = m_pool.back();
        m_pool.pop_back();
      }
      dynamic_cast<LyricLine&>(*row).bind(m_lines[static_cast<size_t>(index)], index == m_active,
                                          [this, index] {
                                            if (onSeek) onSeek(index);
                                          });
      row->setParentRaw(this);
      found = m_live.emplace(index, std::move(row)).first;
    }
    auto const position = static_cast<size_t>(index);
    found->second->arrange(Rect{.x = 20,
                                .y = m_offsets[position],
                                .w = std::max(1.0f, m_width - 40),
                                .h = m_offsets[position + 1] - m_offsets[position]});
  }
  // Keep keyboard/UIA traversal in lyric order even after row recycling while scrolling backwards.
  m_kids.clear();
  for (auto const& [index, row] : m_live) {
    (void)index;
    m_kids.push_back(row);
  }
}

}  // namespace cr
