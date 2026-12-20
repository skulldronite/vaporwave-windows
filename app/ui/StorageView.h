// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "gfx/StorageUsage.h"
#include "ui/Widget.h"

namespace cr {
class StorageUsageView : public Widget {
 public:
  StorageUsage usage;
  bool measured = false;
  Size measure(Size avail) override { return Size{.w = avail.w, .h = 34}; }
  void paint(Painter& painter) override;
};
}  // namespace cr
