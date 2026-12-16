#include "ui/StorageView.h"

#include <algorithm>

namespace cr {
void StorageUsageView::paint(Painter& p) {
  TextStyle value;
  value.size = 25;
  value.weight = 700;
  value.trim = false;
  p.drawText(p.text().layout(measured ? StorageSize(usage.bytes[0]) : L"Measuring...", value,
                             std::max(1.0f, m_bounds.w)).Get(), {}, Pal().text);
}
}  // namespace cr
