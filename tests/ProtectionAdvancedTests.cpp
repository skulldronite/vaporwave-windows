// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "audio/AudioEngine.h"
#include "audio/AudioProtection.h"
#include "audio/Decoder.h"
#include "audio/EqHeadroom.h"
#include "audio/ExportAudio.h"
#include "audio/ExportWriter.h"
#include "audio/Mp3Correction.h"
#include "library/TagReader.h"
#include "library/UserData.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <thread>
#include <vector>

namespace vw::tests {
namespace {
constexpr double pi = std::numbers::pi;
// Independent offline reference: 96-tap Lanczos interpolation on a 32x grid.
// A different window and longer kernel avoid simply testing the meter against itself.
double Reference(const std::vector<float>& samples) {
  double maximum = 0;
  auto const sinc = [](double x) { return std::abs(x) < 1e-12 ? 1 : std::sin(pi * x) / (pi * x); };
  for (int at = 96; at < static_cast<int>(samples.size()) - 96; at += 7) {
    for (int phase = 0; phase < 32; ++phase) {
      double sum = 0, weight = 0;
      for (int i = -47; i <= 48; ++i) {
        double const x = i - phase / 32.0;
        double const c = sinc(x) * sinc(x / 48);
        sum += samples[static_cast<size_t>(at) + static_cast<size_t>(i)] * c;
        weight += c;
      }
      maximum = std::max(maximum, std::abs(sum / weight));
    }
  }
  return maximum;
}
void ReconstructedPeaks() {
  for (double const frequency : {.017, .13, .25, .37, .45}) {
    std::vector<float> samples(4096);
    TruePeakMeter meter;
    float estimated = 0;
    for (size_t i = 0; i < samples.size(); ++i) {
      samples[i] =
          static_cast<float>(1.08 * std::sin(2 * pi * frequency * static_cast<double>(i) + pi / 4));
      float const peak = meter.process(samples[i], -.3f * samples[i]);
      if (i > 96 && i + 96 < samples.size()) estimated = std::max(estimated, peak);
    }
    Near(estimated, Reference(samples), .008);
    AudioProtection protection;
    protection.prepare(48000);
    std::vector<float> result;
    for (size_t i = 0; i < samples.size() + protection.latency(); ++i) {
      float l = i < samples.size() ? samples[i] : 0, r = -.3f * l;
      protection.process(l, r, ProtectionKind::Peak);
      if (i >= protection.latency()) {
        Near(r, -.3f * l, 2e-7);
        result.push_back(l);
      }
    }
    Check(Reference(result) <= 1.00001, "independent reconstruction fits full scale");
    Check(protection.engagedFrames() > 0, "actual reconstructed overs engage protection");
  }
  AudioProtection unity;
  unity.prepare(48000);
  for (int i = 0; i < 5000; ++i) {
    float l = 1, r = -1;
    unity.process(l, r, ProtectionKind::Off);
  }
  for (int i = 0; i < 1000; ++i) {
    float l = 1, r = -1;
    unity.process(l, r, ProtectionKind::Peak);
    Check(l == 1 && r == -1, "exact full scale is valid, not an excessive peak");
  }
  Check(unity.engagedFrames() == 0, "full scale alone does not trigger the limiter");
  // Samples are all below full scale, but the reconstructed tone reaches 1.2.
  TruePeakMeter meter;
  float maximum = 0;
  for (int i = 0; i < 1000; ++i) {
    auto const x = static_cast<float>(1.2 * std::sin(pi * .5 * i + pi / 4));
    Check(std::abs(x) < 1, "intersample fixture has safe stored samples");
    if (i > 96)
      maximum = std::max(maximum, meter.process(x, x));
    else
      meter.process(x, x);
  }
  Check(maximum > 1.19, "meter detects peaks missed by a sample-only check");
}
void LocalCorrections() {
  export_detail::Mp3Correction map;
  map.prepare(static_cast<uint64_t>(48000 * 2), 48000);
  std::vector<float> peaks(48000 * 2 / vw::export_detail::Mp3Correction::stride + 2);
  peaks[300] = 1.08f;
  Check(map.add(peaks), "a decoded overshoot requires a correction");
  Check(map.gain(uint64_t{300} * vw::export_detail::Mp3Correction::stride) < .93f,
        "corrects the measured interval");
  Check(map.gain(100) == 1 && map.gain(95000) == 1, "distant audio remains exactly unity");
  Check(map.affectedFraction() < .1, "isolated peaks do not lower the whole track");
  for (uint64_t i = 1; i < 96000; ++i)
    Check(std::abs(map.gain(i) - map.gain(i - 1)) < .0002f, "correction has no abrupt gain steps");
  std::ranges::fill(peaks, .9f);
  Check(!map.add(peaks), "a verified MP3 needs no additional change");
}
void EqCombinedResponse() {
  std::array<float, 10> gains{};
  Near(EqHeadroomGain(gains, 48000), 1, 1e-7);
  gains[5] = 12;
  Near(EqHeadroomGain(gains, 48000), std::pow(10.0, -12.0 / 20), .001);
  gains[4] = gains[6] = 12;
  Check(EqHeadroomGain(gains, 48000) < std::pow(10.0, -12.0 / 20),
        "overlapping EQ boosts need more headroom than the largest slider");
  AudioEngine engine;
  engine.setEqGain(5, 12);
  Check(engine.eqHeadroomGain() < .26f, "control-thread EQ edits update headroom");
}
void EqComparisonProtection() {
  auto bytes = MakeWave(2);
  for (size_t frame = 0; 44 + frame * 4 + 3 < bytes.size(); ++frame) {
    double const t = static_cast<double>(frame) / 48000;
    auto const sample = static_cast<int16_t>(
        32767 * (.65 * std::sin(2 * pi * 64 * t) + .15 * std::sin(2 * pi * 1000 * t)));
    for (size_t channel = 0; channel < 2; ++channel) {
      bytes[44 + frame * 4 + channel * 2] = static_cast<unsigned char>(sample);
      bytes[45 + frame * 4 + channel * 2] =
          static_cast<unsigned char>(static_cast<uint32_t>(static_cast<uint16_t>(sample)) >> 8U);
    }
  }
  auto const path = TestPath("eq-comparison.wav");
  WriteBytes(path, bytes);
  Track track;
  Check(ReadTrackInfo(path, track), "read EQ comparison source");
  std::vector<float> bypass;
  for (int const bands : {0, 1, 10}) {
    for (bool const limiterOnly : {false, true}) {
      ProtectionSettings policy;
      policy.eqHeadroom = !limiterOnly;
      AudioEngine engine;
      engine.setVolume(1);
      engine.setProtectionSettings(policy);
      engine.setEqEnabled(bands != 0);
      if (bands == 1) engine.setEqGain(1, 12);
      if (bands == 10)
        for (int band = 0; band < 10; ++band)
          engine.setEqGain(band, 12);
      Check(engine.init(true), "headless EQ comparison starts");
      engine.load(track.path, track.durationSec, 0, true);
      auto const until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
      while (engine.loading() && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      Check(!engine.loading() && engine.hasTrack(), "EQ comparison source loaded");
      std::vector<float> heard;
      std::array<float, 2048> block{};
      bool switched = false;
      while (heard.size() < 80000 && std::chrono::steady_clock::now() < until) {
        double const before = engine.renderedSeconds();
        engine.render(block.data(), 1024);
        if (engine.renderedSeconds() > before)
          heard.insert(heard.end(), block.begin(), block.end());
        if ((bands != 0) && !switched && heard.size() >= 40000) {
          policy.eqHeadroom = limiterOnly;
          engine.setProtectionSettings(policy);
          switched = true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
      Check(heard.size() >= 80000 && engine.underruns() == 0, "EQ comparison delivers full audio");
      for (float const sample : heard)
        Check(std::isfinite(sample) && std::abs(sample) <= 1,
              "both EQ modes contain extreme boosts without hard clipping");
      if ((bands != 0) && limiterOnly)
        Check(engine.protectionFrames() > 0, "limiter-only still catches EQ overs");
      if (bands == 0) {
        if (!limiterOnly)
          bypass = heard;
        else
          Check(heard == bypass, "EQ-off audio is identical across comparison modes");
      }
    }
  }
}
void NormalVolumeTransparency() {
  auto const path = TestPath("normal-volume.wav");
  WriteBytes(path, MakeWave(2));
  Track track;
  Check(ReadTrackInfo(path, track), "read Normal source");
  AudioEngine engine;
  engine.setVolume(.5f);
  Check(engine.init(true), "headless Normal output starts");
  engine.load(track.path, track.durationSec, 0, true);
  auto const until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (engine.loading() && std::chrono::steady_clock::now() < until)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  Check(!engine.loading() && engine.hasTrack(), "Normal fixture loaded");
  std::vector<float> heard, reference(static_cast<size_t>(24000 * 2));
  auto const decoder = CreateDecoderFor(path.wstring());
  Check(decoder->open(path.wstring(), engine.sampleRate()), "Normal reference decoder");
  Check(decoder->read(reference.data(), 24000) == 24000, "Normal reference samples");
  std::array<float, 2048> block{};
  for (int i = 0; i < 24; ++i) {
    engine.render(block.data(), 1024);
    heard.insert(heard.end(), block.begin(), block.end());
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  AudioProtection latency;
  latency.prepare(engine.sampleRate());
  for (size_t i = 4000; i < 20000; ++i)
    for (size_t c = 0; c < 2; ++c)
      Near(heard[(i + static_cast<size_t>(2 * latency.latency())) * 2 + c],
           reference[i * 2 + c] * .25f, 1e-7);
  Check(engine.protectionFrames() == 0, "safe Normal playback never engages protection");
  Check(engine.underruns() == 0, "Normal comparison had no missing frames");
}
template <class Source>
std::vector<float> DecodeAll(Source& decoder) {
  std::vector<float> all, block(4096);
  while (auto const n = decoder.read(block.data(), block.size() / 2))
    all.insert(all.end(), block.begin(), block.begin() + static_cast<ptrdiff_t>(n * 2));
  return all;
}
void Mp3DelayAlignment() {
  auto bytes = MakeWave(1);
  for (size_t i = 44; i + 3 < bytes.size(); i += 4) {
    size_t const frame = (i - 44) / 4;
    int16_t const sample =
        frame >= 12000 && frame < 12480
            ? static_cast<int16_t>(14000 * std::sin(static_cast<double>(frame - 12000) * .137))
            : 0;
    for (size_t const c : {size_t{0}, size_t{2}}) {
      bytes[i + c] = static_cast<unsigned char>(sample);
      bytes[i + c + 1] =
          static_cast<unsigned char>(static_cast<uint32_t>(static_cast<uint16_t>(sample)) >> 8U);
    }
  }
  auto const path = TestPath("mp3-alignment-source.wav");
  WriteBytes(path, bytes);
  Track track;
  Check(ReadTrackInfo(path, track), "read MP3 alignment source");
  ExportOptions o;
  o.source = track;
  o.end = track.durationSec;
  o.format = ExportFormat::Mp3;
  o.destination = TestPath("mp3-alignment.mp3");
  ExportProgress progress;
  auto const result = SaveAudioCopy(o, progress);
  auto const decoder = CreateDecoderFor(result.path.wstring());
  Check(decoder->open(result.path.wstring(), 48000), "decode MP3 alignment fixture");
  std::vector<float> const decoded = DecodeAll(*decoder);
  Check(decoded.size() == 96000 && !decoder->readFailed(),
        "LAME delay and padding are removed exactly");
  double best = -1;
  int offset = 1000;
  for (int shift = -700; shift <= 700; ++shift) {
    double correlation = 0;
    for (int i = 12000; i < 12480; ++i)
      correlation += std::sin((i - 12000) * .137) * decoded.at(static_cast<size_t>(i + shift) * 2);
    if (correlation > best) {
      best = correlation;
      offset = shift;
    }
  }
  Check(std::abs(offset) <= 1 && best > 20, "decoded peak times align with source PCM");
  Near(result.encodingGain, 1, 0);
}
void Mp3FloatingDecode() {
  auto const path = TestPath("unprotected-float-decode.mp3");
  ExportOptions o;
  o.format = ExportFormat::Mp3;
  o.mp3Quality = 2;
  o.source.sampleRate = 48000;
  o.source.channels = 2;
  {
    export_detail::Writer writer(o, path);
    std::vector<float> block(2048);
    for (int start = 0; start < 48000; start += 1024) {
      int const count = std::min(1024, 48000 - start);
      for (int i = 0; i < count; ++i) {
        float const x = std::sin((start + i) * .189) > 0 ? .98f : -.98f;
        block[static_cast<size_t>(i) * 2] = x;
        block[static_cast<size_t>(i) * 2 + 1] = x * .7f;
      }
      writer.write(std::span(block).first(static_cast<size_t>(count) * 2));
    }
    writer.finish();
  }
  auto const decoder = CreateDecoderFor(path.wstring());
  Check(decoder->open(path.wstring(), 48000), "open intentionally hot MP3 fixture");
  std::vector<float> block(4096);
  float peak = 0;
  bool fractional = false;
  while (auto const n = decoder->read(block.data(), block.size() / 2))
    for (size_t i = 0; i < n * 2; ++i) {
      peak = std::max(peak, std::abs(block[i]));
      double const scaled = static_cast<double>(block[i]) * 32768;
      fractional |= std::abs(scaled - std::round(scaled)) > .001;
    }
  Check(!decoder->readFailed() && fractional, "MP3 decoding preserves floating-point precision");
  Check(peak > 1.01f, "decoder exposes codec overs before protection instead of clipping them");
}
void DitherAndPersistence() {
  auto const path = TestPath("dither-source.wav");
  auto bytes = MakeWave(1);
  std::fill(bytes.begin() + 44, bytes.end(), static_cast<unsigned char>(0));
  WriteBytes(path, bytes);
  Track track;
  Check(ReadTrackInfo(path, track), "read silent fixture");
  ExportOptions o;
  o.source = track;
  o.end = track.durationSec;
  o.bits = 16;
  o.format = ExportFormat::Wave;
  o.destination = TestPath("dithered.wav");
  ExportProgress progress;
  auto const result = SaveAudioCopy(o, progress);
  auto const decoder = CreateDecoderFor(result.path.wstring());
  Check(decoder->open(result.path.wstring(), 48000), "decode dithered output");
  std::vector<float> block(4096);
  bool nonzero = false, independent = false;
  double mean = 0;
  uint64_t count = 0;
  while (auto const n = decoder->read(block.data(), block.size() / 2))
    for (size_t i = 0; i < n * 2; i += 2) {
      Check(std::abs(block[i]) <= 1.0 / 32768, "16-bit dither stays within one quantization step");
      nonzero |= block[i] != 0;
      independent |= block[i] != block[i + 1];
      mean += block[i];
      ++count;
    }
  Check(nonzero && independent && !decoder->readFailed(),
        "final dither is independent per channel");
  Check(std::abs(mean / static_cast<double>(count)) < 1e-6, "dither has negligible DC bias");
  WriteText(TestPath("state.json"), R"({"settings":{"protectionKind":1,
      "protectionEnabled":0,"normalSafety":false,"eqAutoHeadroom":false,"eqLimiterOnly":false}})");
  UserData loaded;
  loaded.load();
  auto const policy = vw::Settings::protection();
  Check(policy.kind == ProtectionKind::Peak && policy.enabled == 62 && policy.normalSafety &&
            !policy.eqHeadroom,
        "retired testing settings cannot disable safety");
  loaded.markDirty();
  loaded.save();
  auto const saved = ReadText(TestPath("state.json"));
  Check(saved.find("protectionKind") == std::string::npos &&
            saved.find("normalSafety") == std::string::npos &&
            saved.find("eqLimiterOnly") == std::string::npos,
        "retired preferences are removed when saving");
}
}  // namespace
std::span<const Case> ProtectionAdvancedCases() {
  static const Case cases[] = {
      {.name = "independent-true-peak-reference", .run = ReconstructedPeaks},
      {.name = "localized-mp3-envelope", .run = LocalCorrections},
      {.name = "combined-eq-headroom", .run = EqCombinedResponse},
      {.name = "eq-comparison-protection", .run = EqComparisonProtection},
      {.name = "normal-volume-transparency", .run = NormalVolumeTransparency},
      {.name = "mp3-delay-alignment", .run = Mp3DelayAlignment},
      {.name = "mp3-floating-decode", .run = Mp3FloatingDecode},
      {.name = "dither-and-settings-persistence", .run = DitherAndPersistence}};
  return cases;
}
}  // namespace vw::tests
