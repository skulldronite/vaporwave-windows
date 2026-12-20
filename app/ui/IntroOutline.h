// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/Widget.h"

namespace cr::intro_detail {
struct Lettering {
  std::vector<std::vector<Point>> contours;
  std::vector<float> lengths;
  float total = 0;
  Rect bounds;
};
bool BuildLettering(Lettering& result);
}  // namespace cr::intro_detail
