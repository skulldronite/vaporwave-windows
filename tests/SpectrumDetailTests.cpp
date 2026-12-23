// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "audio/AudioEngine.h"
#include "audio/Dsp.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <numbers>
#include <random>
#include <set>
#include <thread>

namespace vw::tests {
namespace {
using Bands = std::array<float, SpectrumAnalyzer::kBands>;
std::vector<float> Tone(float frequency, float rate = 48000,
                        int samples = SpectrumAnalyzer::kFft * 3) {
  std::vector<float> signal(static_cast<size_t>(samples));
  for (size_t i = 0; i < signal.size(); ++i)
    signal[i] = 0.1f * static_cast<float>(std::sin(2 * std::numbers::pi * frequency *
                                                   static_cast<double>(i) / rate));
  return signal;
}
Bands Read(SpectrumAnalyzer const& analyzer) {
  Bands bands{};
  analyzer.read(bands.data(), static_cast<int>(bands.size()));
  return bands;
}
size_t Peak(Bands const& bands) {
  return static_cast<size_t>(std::ranges::max_element(bands) - bands.begin());
}
void BroadPeakReadBounds() {
  std::seed_seq seed{613};  // fixed, so a failure can be repeated
  std::mt19937 random(seed);
  std::uniform_real_distribution<float> noise(-0.25f, 0.25f);
  std::vector<float> signal(static_cast<size_t>(SpectrumAnalyzer::kFft * 3));
  std::ranges::generate(signal, [&] { return noise(random); });
  for (float const rate : {8000.0f, 44100.0f, 48000.0f, 96000.0f, 192000.0f, 384000.0f}) {
    SpectrumAnalyzer analyzer;
    analyzer.init(rate);
    analyzer.push(signal.data(), static_cast<int>(signal.size()));
    auto const broad = Read(analyzer);
    for (float const value : broad)
      Check(std::isfinite(value) && value >= 0 && value <= 1, "valid broad peak energy");
    for (int const count : {16, 24}) {
      std::vector<float> narrow(static_cast<size_t>(count));
      analyzer.read(narrow.data(), count);
      for (int i = 0; i < count; ++i) {
        int const first = i * SpectrumAnalyzer::kBands / count;
        int const last = (i + 1) * SpectrumAnalyzer::kBands / count;
        Near(narrow[static_cast<size_t>(i)],
             *std::max_element(broad.begin() + first, broad.begin() + last), 1e-6);
      }
    }
    std::array<float, 256> oversized{};
    analyzer.read(oversized.data(), static_cast<int>(oversized.size()));
    Check(std::equal(broad.begin(), broad.end(), oversized.begin()),
          "peak bands survive oversize read");
    Check(std::all_of(oversized.begin() + SpectrumAnalyzer::kBands, oversized.end(),
                      [](float value) { return value == 0; }),
          "excess outputs stay bounded");
  }
}
void TransientsAndSustainedPeaks() {
  for (float const frequency : {80.0f, 1000.0f, 6000.0f}) {
    SpectrumAnalyzer analyzer;
    analyzer.init(48000);
    auto signal = Tone(frequency);
    // A brief event must already register after one original-length analysis window.
    analyzer.push(signal.data(), SpectrumAnalyzer::kFft);
    auto const onset = Read(analyzer);
    Check(std::ranges::max(onset) > 0.3f, "bass/mid/treble onset visible within 1024 samples");
    // Sustained energy must stay raised, including bass surrounded by quiet frequencies.
    analyzer.push(signal.data() + SpectrumAnalyzer::kFft, SpectrumAnalyzer::kFft * 2);
    auto const held = Read(analyzer);
    size_t const peak = Peak(held);
    Check(held[peak] > 0.3f && held[peak] >= onset[peak] - 0.05f, "sustained peak stays raised");
    if (frequency == 80) Check(peak < 8, "sustained bass remains in low frequency bands");
    std::vector<float> silence(48000 / 2, 0);
    analyzer.push(silence.data(), static_cast<int>(silence.size()));
    Check(std::ranges::max(Read(analyzer)) < 0.001f, "peaks release when the real signal stops");
  }
}
void PlaybackFeedsWideSpectrum() {
  // The ordinary stereo fixture is anti-phase; make both channels equal for a mono spectrum.
  // Three defaults plus the longest custom FFT need more than two seconds of source audio.
  auto bytes = MakeWave(4);
  for (size_t offset = 44; offset + 3 < bytes.size(); offset += 4) {
    bytes[offset + 2] = bytes[offset];
    bytes[offset + 3] = bytes[offset + 1];
  }
  auto const path = TestPath("wide-spectrum.wav");
  WriteBytes(path, bytes);
  AudioEngine audio;
  Check(audio.init(true), "headless spectrum engine");
  audio.setVolume(1);
  audio.load(PathToUtf8(path), 1, 0, true);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (audio.loading() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  Check(audio.hasTrack() && !audio.loading() && !audio.consumeLoadFailed(),
        "spectrum fixture loads");
  std::array<float, 2048> block{};
  Bands bands{};
  std::array<float, 256> measured{};
  for (int i = 0; i < 40; ++i) {
    audio.networkSpectrum(measured.data(), 256);
    audio.render(block.data(), 1024);
  }
  audio.networkSpectrum(measured.data(), 256);
  Check(std::ranges::max(measured) > 0.1f, "decoded playback feeds Resonance analysis");
  audio.spectrum(bands.data(), static_cast<int>(bands.size()));
  audio.render(block.data(), 1024);
  audio.spectrum(bands.data(), static_cast<int>(bands.size()));
  Check(std::ranges::max(bands) > 0.1f, "Alternative retains original analyser output");
  audio.shutdown();
}
}  // namespace
std::span<const Case> SpectrumDetailCases() {
  static const Case cases[] = {
      {.name = "broad-peak-read-bounds", .run = BroadPeakReadBounds},
      {.name = "transients-and-sustained-peaks", .run = TransientsAndSustainedPeaks},
      {.name = "playback-feeds-production-spectrum", .run = PlaybackFeedsWideSpectrum},
      {.name = "network-archive-compatibility", .run = NetworkProfileChecks}};
  return cases;
}
}  // namespace vw::tests
