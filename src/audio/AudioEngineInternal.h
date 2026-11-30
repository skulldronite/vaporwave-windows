#pragma once

#include "audio/AudioEngine.h"
#include "audio/Dsp.h"
#include "miniaudio.h"
#include "signalsmith-stretch.h"

namespace vw {

struct AudioEngine::Impl {
    ma_device device{.type = ma_device_type_playback};
    bool deviceInit = false;

    signalsmith::stretch::SignalsmithStretch<float> stretch;
    Biquad eq[2][kEqBands];
    SpectrumAnalyzer spectrum;

    std::vector<float> inL, inR, outL, outR, tmp, mono, seekL, seekR;
};

}  // namespace vw
