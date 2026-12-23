// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "ui/TempoModes.h"

namespace vw::tests {
namespace {
using namespace cr;

// The Slowed and Nightcore quick buttons light up only for their own preset: Mellow and Rush share
// a speed with them but not the pitch.
void QuickButtonsNeedSpeedAndPitch() {
  Check(IsSlowed(0.85f, 0.85f), "Slowed is 0.85 / 0.85");
  Check(IsNightcore(1.25f, 1.25f), "Nightcore is 1.25 / 1.25");
  Check(!IsSlowed(0.85f, 0.95f), "Mellow (0.85 / 0.95) is not Slowed");
  Check(!IsNightcore(1.25f, 1.05f), "Rush (1.25 / 1.05) is not Nightcore");
  Check(!IsSlowed(1.0f, 1.0f) && !IsNightcore(1.0f, 1.0f), "Normal lights neither");
  Check(IsSlowed(0.8501f, 0.8499f), "a hair off still counts (slider steps are 0.05)");
}

}  // namespace

std::span<const Case> TempoCases() {
  static const Case cases[] = {
      {.name = "tempo-quick-buttons-need-pitch", .run = QuickButtonsNeedSpeedAndPitch}};
  return cases;
}
}  // namespace vw::tests
