// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Helpers for icons drawn from paths. A path geometry belongs to the Direct2D factory, not to the
// graphics device, so one built here stays valid when the device is recreated. Build it once and
// draw it every frame instead of building a new one per frame.
#include "ui/WidgetPrimitives.h"

#include <span>

namespace cr {

// A path through `points`: closed paths are for filling, open ones for stroking. Null on failure.
ComPtr<ID2D1PathGeometry> MakePolyPath(std::span<const Point> points, bool closed);

// Round caps and round joins: what a polyline icon wants. Null on failure.
ComPtr<ID2D1StrokeStyle> MakeRoundStroke();

}  // namespace cr
