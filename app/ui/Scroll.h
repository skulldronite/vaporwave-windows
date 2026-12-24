// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Scrolling and virtualised lists. A ScrollView shows a window onto a taller piece of content
// (smooth wheel / touchpad scrolling, a slim scroll bar you can drag). VirtualItems is the content
// for long lists and grids of cards: only the rows that are on screen (plus one row either side)
// exist as widgets; widgets that leave the screen are reused for the rows that enter.
#include "ui/Widget.h"

#include <cmath>
#include <functional>
#include <unordered_map>

namespace cr {

// content that wants to know which part of it is visible (to build only that part)
class ViewportAware {
 public:
  ViewportAware() = default;
  ViewportAware(const ViewportAware&) = delete;
  ViewportAware& operator=(const ViewportAware&) = delete;
  ViewportAware(ViewportAware&&) = delete;
  ViewportAware& operator=(ViewportAware&&) = delete;
  virtual ~ViewportAware() = default;
  virtual void setViewport(float top, float viewHeight) = 0;
};

// A place in a labelled list (the first row of a letter) and the scroll offset that shows it.
struct ScrollLabelStop {
  std::wstring label;
  float offset = 0;
};

class ScrollView : public Widget {
 public:
  void setContent(const std::shared_ptr<Widget>& c);
  Size measure(Size avail) override { return avail; }
  void arrange(Rect r) override;
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  void captureLost() override;
  bool key(const KeyEvent& e) override;
  // True when a finger at `local` should grab the scroll bar: the bar's gutter, or (while the bar
  // is showing) a finger-sized area around its thumb.
  bool touchBarHit(Point local) const;
  // Every distinct bubbleText label in order, with the offset where it starts (empty without one).
  std::vector<ScrollLabelStop> labelStops() const;

  void scrollTo(float y, bool animate = true);
  float offset() const { return m_pos; }
  bool canScroll() const { return maxOffset() > 0; }
  void stopMotion() { scrollTo(m_pos, false); }
  bool moving() const { return m_dragging || std::abs(m_pos - m_target) > 0.01f; }
  bool reserveScrollbar = true;   // menus reclaim the gutter when all rows fit
  bool centerVertically = false;  // content shorter than the view sits in the middle of it
  std::function<std::wstring(float offset)>
      bubbleText;  // optional: text shown next to the thumb while dragging (A..Z jump)

 private:
  float maxOffset() const { return std::max(0.0f, m_contentH - m_bounds.h); }
  Rect thumbRect() const;
  void touch();  // shows the scroll bar for a moment

  std::shared_ptr<Widget> m_content;
  float m_pos = 0, m_target = 0, m_contentH = 0, m_offX = 0, m_offY = 0;
  double m_last = 0, m_barUntil = 0;
  bool m_dragging = false, m_overBar = false, m_hovered = false;
  float m_dragGrab = 0;
  AnimatedFloat m_bar{0};
};

// a vertical list (one column) or grid (as many columns as fit) of reusable item widgets
class VirtualItems : public Widget, public ViewportAware {
 public:
  std::function<std::shared_ptr<Widget>()> create;  // makes a new item widget
  std::function<void(Widget&, int index)> bind;  // fills an item widget with the data for `index`

  bool grid = false;
  float itemHeight = 56;
  float cellWidth = 190;  // grid: preferred cell width (cells grow a little to fill the row)
  float gapX = 16, gapY = 2;
  Insets padding;
  std::function<float(float cellWidth)>
      cellHeight;  // grid cells whose height follows their (stretched) width
  // Optional non-grid row/gap scale during departures; absent for the normal fixed-height path.
  std::function<float(int index)> itemScale;
  int indexAtOffset(float offset) const;

  void setCount(int n);
  // Search-only keyed reconciliation. Other lists retain their existing fixed-row path.
  void setKeys(std::vector<uint64_t> keys, bool animate, float previousScroll = 0,
               bool staggerRemoval = false);
  void paint(Painter& painter) override;
  int count() const { return m_count; }
  void rebind();  // the data changed: refill every visible item

  Size measure(Size avail) override;
  void arrange(Rect r) override;
  void setViewport(float top, float viewHeight) override;
  Widget* realized(int index);
  void raise(Widget* row);  // draw this row over the others (a row being moved)
  Widget* hitTest(Point local)
      override;  // the gaps between items belong to the nearest item (no dead strips for hover)

 private:
  void computeLayout(float availableWidth);
  Rect cellRect(int index) const;
  void realize();

  struct RowMotion {
    uint64_t key = 0;
    std::shared_ptr<Widget> row;
    AnimatedFloat y{0}, alpha{1};
  };
  std::vector<uint64_t> m_keys;
  std::unordered_map<int, std::shared_ptr<RowMotion>> m_rowMotion;
  std::vector<std::shared_ptr<RowMotion>> m_departing;
  bool m_filterEnter = false;
  int m_count = 0, m_cols = 1;
  float m_cellW = 0, m_rowH = 0, m_totalH = 0;
  float m_vTop = 0, m_vH = 0;
  int m_first = 0, m_last = -1;  // realised index range
  std::unordered_map<int, std::shared_ptr<Widget>> m_live;
  std::vector<std::shared_ptr<Widget>> m_pool;
  std::weak_ptr<Widget> m_raised;
  std::vector<float> m_offsets, m_heights;
};

}  // namespace cr
