// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/StorageView.h"

#include "util/I18n.h"

#include <algorithm>

namespace cr {
void StorageUsageView::paint(Painter& painter) {
  TextStyle value;
  value.size = 25;
  value.weight = 700;
  value.trim = false;
  painter.drawText(painter.text()
                       .layout(measured ? StorageSize(usage.bytes[0]) : Tr(L"Measuring..."), value,
                               std::max(1.0f, m_bounds.w))
                       .Get(),
                   {}, Pal().text);
}
}  // namespace cr
