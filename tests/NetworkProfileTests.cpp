// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ArchivedNetworkSpectrum.h"
#include "TestSupport.h"
#include "audio/NetworkSpectrum.h"
#include "ui/NetworkVisualizer.h"
#include "ui/SpectrumResponse.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <random>
#include <utility>

namespace vw::tests {
namespace {
void ArchivedAnalysisMatches() {
  for (float const rate : {8000.0f, 44100.0f, 48000.0f, 96000.0f, 192000.0f, 384000.0f}) {
    ArchivedNetworkSpectrum archived;
    NetworkSpectrum current;
    archived.init(rate);
    current.init(rate);
    std::seed_seq seed{1848};  // fixed, so a failure can be repeated
    std::mt19937 random(seed);
    std::uniform_real_distribution<float> noise(-0.01f, 0.01f);
    std::array<float, 32768> signal{};
    for (size_t i = 0; i < signal.size(); ++i) {
      double const time = static_cast<double>(i) / rate;
      signal[i] = noise(random);
      for (float const hz : {93.75f, 750.0f, 2300.0f, 2500.0f})
        signal[i] += 0.025f * static_cast<float>(std::sin(2 * std::numbers::pi * hz * time));
    }
    // Feed mixed chunk sizes across FFT/hop boundaries, not only whole windows.
    for (int offset = 0; std::cmp_less(offset, signal.size());) {
      int const count = std::min(733, static_cast<int>(signal.size()) - offset);
      archived.push(signal.data() + offset, count);
      current.push(signal.data() + offset, count);
      std::array<float, 256> actual{}, expected{};
      archived.read(expected.data(), 256);
      current.read(actual.data(), 256);
      for (size_t i = 0; i < actual.size(); ++i)
        Near(actual[i], expected[i], 0.000002);
      for (int const bars : {16, 40, 80, 128, 256}) {
        std::array<float, 256> pooled{};
        archived.read(pooled.data(), bars);
        for (int i = 0; i < bars; ++i)
          Near(cr::NetworkPooledLevel(actual, i, bars), pooled[static_cast<size_t>(i)], 0.000002);
      }
      offset += count;
    }
    signal.fill(0);
    archived.push(signal.data(), static_cast<int>(signal.size()));
    current.push(signal.data(), static_cast<int>(signal.size()));
    std::array<float, 256> actual{}, expected{};
    archived.read(expected.data(), 256);
    current.read(actual.data(), 256);
    for (size_t i = 0; i < actual.size(); ++i)
      Near(actual[i], expected[i], 0.000002);
  }
}
void FullnessAndFlutter() {
  std::array<float, 17> peaks{};
  peaks[8] = 1;
  for (int width = 0; width <= 8; ++width) {
    for (float const blend : {0.0f, 25.0f, 75.0f, 150.0f}) {
      Near(cr::NetworkShoulderLevel(peaks, 8, 17, blend, width), 1, 1e-6);
      for (int bar = 0; bar < 17; ++bar) {
        float const level = cr::NetworkShoulderLevel(peaks, bar, 17, blend, width);
        Check(level >= peaks[static_cast<size_t>(bar)] && level <= 1,
              "blend preserves strong peaks and remains bounded");
        if (blend == 0 || width == 0 || std::abs(bar - 8) > width)
          Near(level, peaks[static_cast<size_t>(bar)], 1e-6);
      }
    }
  }
  Near(cr::NetworkShoulderLevel(peaks, 7, 17, 25, 1), 0.25, 1e-6);
  Near(cr::NetworkShoulderLevel(peaks, 6, 17, 25, 1), 0, 1e-6);
  peaks.fill(0);
  for (int bar = 0; bar < 17; ++bar)
    Near(cr::NetworkShoulderLevel(peaks, bar, 17, 150, 8), 0, 1e-6);
  for (float const height : {80.0f, 232.0f, 700.0f, 1440.0f}) {
    float const baseline = cr::NetworkHeight(0, height, 0);
    for (float const fullness : {0.0f, 25.0f, 50.0f, 100.0f}) {
      Near(cr::NetworkHeight(0, height, fullness), baseline, 1e-6);
      Near(cr::NetworkHeight(1, height, fullness), height - 4, 0.0002);
      float previous = baseline;
      for (int step = 0; step <= 1000; ++step) {
        float const level = static_cast<float>(step) / 1000;
        float const value = cr::NetworkHeight(level, height, fullness);
        float const original = std::max(4.0f, (height - 4) * (0.04f + 0.96f * level));
        if (fullness == 0) Near(value, original, 1e-6);
        Check(value >= previous && value >= original - 0.0002f && value <= height,
              "fullness is monotonic, lifts activity and never overflows");
        previous = value;
      }
      Check(cr::NetworkHeight(0.3f, height, fullness) <= cr::NetworkHeight(0.8f, height, fullness),
            "fullness preserves level ordering");
    }
  }
  float filtered = 0.5f, previous = 0.5f, movement = 0;
  for (int frame = 0; frame < 120; ++frame) {
    float const target = frame % 2 == 0 ? 0.48f : 0.52f;
    Near(cr::NetworkFlutter(previous, target, 0.016f, 0), target, 1e-6);
    filtered = cr::NetworkFlutter(filtered, target, 0.016f, 100);
    movement += std::abs(filtered - previous);
    previous = filtered;
  }
  Check(movement < 1, "flutter reduction suppresses repeated small fluctuations");
  Near(cr::NetworkFlutter(0.2f, 0.9f, 0.016f, 100), 0.9, 1e-6);
  Near(cr::NetworkFlutter(0.5f, 0, 0.016f, 100), 0, 1e-6);
  // Existing display envelope is still the archived 20/90ms formula at bypass.
  cr::VisualizerTuning timing;
  timing.rise = 20;
  timing.fall = 90;
  for (float const target : {0.1f, 0.7f, 1.0f}) {
    float const tau = target > 0.4f ? 0.020f : 0.090f;
    Near(cr::VisualizerEnvelope(0.4f, target, 0.016f, timing),
         0.4f + (target - 0.4f) * (1 - std::exp(-0.016f / tau)), 1e-6);
  }
}
}  // namespace
void NetworkProfileChecks() {
  ArchivedAnalysisMatches();
  FullnessAndFlutter();
}
}  // namespace vw::tests
