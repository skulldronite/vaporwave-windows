// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Scroll.h"

#include <map>

namespace cr {

// Wrapped lines have measured heights; only rows near the viewport are instantiated.
class SyncedLyrics : public Widget, public ViewportAware {
 public:
  void setLines(std::vector<std::wstring> lines);
  void setActive(int index);
  float centreFor(int index) const;
  Size measure(Size avail) override;
  void arrange(Rect rect) override;
  void setViewport(float top, float viewHeight) override;
  std::function<void(int)> onSeek;

 private:
  void compute(float availableWidth);
  void realize();
  void releaseRows();
  std::vector<std::wstring> m_lines;
  std::vector<float> m_offsets;
  std::map<int, std::shared_ptr<Widget>> m_live;
  std::vector<std::shared_ptr<Widget>> m_pool;
  int m_active = -1;
  float m_width = -1, m_total = 250, m_top = 0, m_viewHeight = 0;
};

}  // namespace cr
