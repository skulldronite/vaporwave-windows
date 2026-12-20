// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include "audio/AudioEngine.h"
#include "audio/Dsp.h"
#include "miniaudio.h"
#include "signalsmith-stretch.h"

namespace vw {

struct AudioEngine::Impl {
  std::unique_ptr<ma_device> device = std::make_unique_for_overwrite<ma_device>();
  bool deviceInit = false;

  signalsmith::stretch::SignalsmithStretch<float> stretch;
  Biquad eq[2][kEqBands];
  AudioProtection protection;
  AudioProtection finalSafety;
  float eqHeadroom = 1;
  uint32_t unityBlend = 0;
  SpectrumAnalyzer spectrum;

  std::vector<float> inL, inR, outL, outR, tmp, mono, seekL, seekR;
};

}  // namespace vw
