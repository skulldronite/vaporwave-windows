// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Tempo presets match both speed and pitch. Split buttons remember a choice per speed family.
#include "library/UserData.h"
#include "util/I18n.h"

#include <cmath>
#include <memory>

namespace cr {

[[nodiscard]] inline bool IsTempo(float speed, float pitch, float speedWanted, float pitchWanted) {
  return std::abs(speed - speedWanted) < 0.01f && std::abs(pitch - pitchWanted) < 0.01f;
}
[[nodiscard]] inline bool IsSlowed(float speed, float pitch) {
  return IsTempo(speed, pitch, 0.85f, 0.85f);
}
[[nodiscard]] inline bool IsNightcore(float speed, float pitch) {
  return IsTempo(speed, pitch, 1.25f, 1.25f);
}

class IconButton;
std::shared_ptr<IconButton> MakeTempoButton(bool fast, float height);
void SyncTempoButton(IconButton& button);
inline constexpr const wchar_t* kTempoNames[] = {TrNoop(L"Slowed"), TrNoop(L"Mellow"),
                                                 TrNoop(L"Rush"), TrNoop(L"Nightcore")};
vw::Settings::TempoPreset TempoPresetAt(int index);  // -1 is immutable Normal
// The preset behind a chip in a preset row: Normal sits third, so the chips after it shift by one.
inline int TempoChipPreset(int chip) {
  if (chip == 2) return -1;
  return chip > 2 ? chip - 1 : chip;
}
void ApplyTempoPreset(int index);
void ShowTempoPresetEditor();

}  // namespace cr
