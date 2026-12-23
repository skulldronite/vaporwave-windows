// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "audio/Dsp.h"
#include "audio/RingBuffer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <numeric>
#include <random>
#include <thread>

namespace vw::tests {
namespace {

void RingWrapAndOrder() {
  RingBuffer ring;
  ring.init(8);
  std::array<float, 12> first{1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6};
  ring.write(first.data(), 6);
  std::array<float, 10> out{};
  ring.read(out.data(), 5);
  Check(std::equal(out.begin(), out.end(), first.begin()), "stereo order before wrap");
  ring.write(first.data(), 6);
  std::array<float, 14> wrapped{};
  ring.read(wrapped.data(), 7);
  Check(wrapped[0] == 6 && wrapped[1] == -6, "unread tail survives wrap");
  Check(std::equal(first.begin(), first.end(), wrapped.begin() + 2), "stereo order across wrap");
  Check(ring.readable() == 0 && ring.writable() == 8 && ring.writePos() == 12, "absolute counters");
  ring.write(first.data(), 6);
  ring.setReadPos(ring.writePos());
  Check(ring.readable() == 0, "consumer seek discards buffered frames");
}

void RingConcurrentTransfer() {
  RingBuffer ring;
  ring.init(1024);
  constexpr size_t count = 50000;
  std::vector<float> output(count * 2);
  std::jthread producer([&] {
    std::array<float, 128> block{};
    for (size_t frame = 0; frame < count;) {
      size_t const amount = std::min({ring.writable(), size_t{64}, count - frame});
      if (amount == 0) {
        std::this_thread::yield();
        continue;
      }
      for (size_t i = 0; i < amount; ++i) {
        block[i * 2] = static_cast<float>(frame + i);
        block[i * 2 + 1] = -static_cast<float>(frame + i);
      }
      ring.write(block.data(), amount);
      frame += amount;
    }
  });
  for (size_t frame = 0; frame < count;) {
    size_t const amount = std::min({ring.readable(), size_t{37}, count - frame});
    if (amount == 0) {
      std::this_thread::yield();
      continue;
    }
    ring.read(output.data() + frame * 2, amount);
    frame += amount;
  }
  producer.join();
  for (size_t frame = 0; frame < count; ++frame) {
    Near(output[frame * 2], static_cast<double>(frame), 0);
    Near(output[frame * 2 + 1], -static_cast<double>(frame), 0);
  }
}

double FilterRms(float gain) {
  Biquad filter;
  filter.setPeaking(1000, 1, gain, 48000);
  std::vector<float> signal(48000);
  for (size_t i = 0; i < signal.size(); ++i)
    signal[i] =
        static_cast<float>(std::sin(2 * std::numbers::pi * 1000 * static_cast<double>(i) / 48000));
  filter.process(signal.data(), static_cast<int>(signal.size()));
  double const sum =
      std::accumulate(signal.begin() + 24000, signal.end(), 0.0,
                      [](double total, float sample) { return total + sample * sample; });
  return std::sqrt(sum / 24000);
}

void EqualizerResponse() {
  Near(FilterRms(0), std::numbers::sqrt2 / 2, 0.001);
  Near(FilterRms(6) / FilterRms(0), std::pow(10.0, 6.0 / 20), 0.003);
  Near(FilterRms(-6) / FilterRms(0), std::pow(10.0, -6.0 / 20), 0.003);
  Biquad filter;
  filter.setPeaking(16000, 0.7f, 12, 8000);
  std::array<float, 8000> impulse{};
  impulse[0] = 1;
  filter.process(impulse.data(), static_cast<int>(impulse.size()));
  Check(std::ranges::all_of(impulse, [](float value) { return std::isfinite(value); }),
        "stable low-rate EQ");
  Near(impulse.back(), 0, 0.00001);
  filter.reset();
  std::array<float, 64> silence{};
  filter.process(silence.data(), static_cast<int>(silence.size()));
  Check(std::ranges::all_of(silence, [](float value) { return value == 0; }),
        "reset clears filter history");
}

void SpectrumBoundsAndDecay() {
  SpectrumAnalyzer spectrum;
  spectrum.init(48000);
  std::array<float, static_cast<size_t>(SpectrumAnalyzer::kFft * 2)> signal{};
  for (size_t i = 0; i < signal.size(); ++i)
    signal[i] =
        static_cast<float>(std::sin(2 * std::numbers::pi * 1000 * static_cast<double>(i) / 48000));
  spectrum.push(signal.data(), static_cast<int>(signal.size()));
  std::array<float, SpectrumAnalyzer::kBands> bands{};
  spectrum.read(bands.data(), static_cast<int>(bands.size()));
  Check(std::ranges::all_of(bands, [](float value) { return value >= 0 && value <= 1; }),
        "normalized bands");
  auto const peak = std::ranges::max_element(bands);
  auto const index = static_cast<size_t>(peak - bands.begin());
  Check(index >= 10 && index <= 14 && *peak > 0.5f, "tone appears in expected frequency region");
  spectrum.decay(0.5f);
  std::array<float, SpectrumAnalyzer::kBands> decayed{};
  spectrum.read(decayed.data(), static_cast<int>(decayed.size()));
  for (size_t i = 0; i < bands.size(); ++i)
    Near(decayed[i], bands[i] * 0.5, 0.000001);
}

}  // namespace

std::span<const Case> AudioPrimitiveCases() {
  static const Case cases[] = {{.name = "ring-wrap-stereo", .run = RingWrapAndOrder},
                               {.name = "ring-concurrent-transfer", .run = RingConcurrentTransfer},
                               {.name = "equalizer-response", .run = EqualizerResponse},
                               {.name = "spectrum-bounds-decay", .run = SpectrumBoundsAndDecay}};
  return cases;
}

}  // namespace vw::tests
