// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "audio/AudioEngine.h"
#include "audio/AudioProtection.h"
#include "audio/Decoder.h"
#include "audio/ExportAudio.h"
#include "library/TagReader.h"
#include "library/UserData.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <thread>

namespace vw::tests {
namespace {
std::vector<float> Process(const std::vector<float>& input, ProtectionKind kind, uint32_t rate) {
  AudioProtection protection;
  protection.prepare(rate);
  std::vector<float> result;
  for (size_t i = 0; i < input.size() / 2 + protection.latency(); ++i) {
    float l = i * 2 < input.size() ? input[i * 2] : 0;
    float r = i * 2 < input.size() ? input[i * 2 + 1] : 0;
    protection.process(l, r, kind);
    if (i >= protection.latency()) {
      result.push_back(l);
      result.push_back(r);
    }
  }
  return result;
}
void TransparentAndProtected() {
  for (uint32_t const rate : {8000u, 44100u, 48000u, 192000u}) {
    std::vector<float> quiet;
    for (int i = 0; i < 6000; ++i) {
      float const x = .98f * std::sin(static_cast<float>(i) * .13f);
      quiet.push_back(x);
      quiet.push_back(x * -.37f);
    }
    Check(Process(quiet, ProtectionKind::Off, rate) == quiet, "bypass preserves exact samples");
    Check(Process(quiet, ProtectionKind::Peak, rate) == quiet,
          "new protection preserves valid peaks above the former 90 percent threshold");
    auto loud = quiet;
    for (size_t i = 4000; i < 6500; ++i)
      loud[i] *= 3;
    Check(Process(loud, ProtectionKind::Off, rate) == loud, "bypass does not silently limit");
    auto limited = Process(loud, ProtectionKind::Peak, rate);
    bool reduced = false;
    for (size_t i = 0; i < limited.size(); i += 2) {
      Check(std::isfinite(limited[i]) && std::abs(limited[i]) <= 1,
            "lookahead safely contains sustained and transient overs");
      Near(limited[i + 1], limited[i] * -.37f, 2e-7);
      reduced |= std::abs(limited[i]) < std::abs(loud[i]) - .001f;
    }
    Check(reduced, "protection actually acts on excessive peaks");
    AudioProtection release;
    release.prepare(rate);
    for (uint32_t i = 0; i < rate + 1000; ++i) {
      float l = i < 1000 ? 3.0f : .2f, r = l;
      release.process(l, r, ProtectionKind::Peak);
      if (i == rate + 999) Near(l, .2, 1e-6);
    }
  }
}
void ModeSettings() {
  auto const p = vw::Settings::protection();
  Check(p.resolve(1, 1) == ProtectionKind::Off, "Normal defaults to transparent bypass");
  Check(p.resolve(1, 1, true) == ProtectionKind::Peak, "active EQ gets protection");
  for (auto const& preset : p.presets)
    Check(p.resolve(preset.speed, preset.pitch) == ProtectionKind::Peak, "preset protected");
  Check(p.resolve(1.1f, .8f) == ProtectionKind::Peak, "custom preset stays protected");
  Check(p.normalSafety && !p.eqHeadroom, "factory protection uses limiter-only EQ");
  Check(p.resolve(1, 1) == ProtectionKind::Off && p.resolve(1, 1, true) == ProtectionKind::Peak &&
            p.resolve(.85f, .85f) == ProtectionKind::Peak,
        "Normal, EQ and tempo protection routing remain intact");
}
Track Fixture() {
  auto bytes = MakeWave(2);
  // 16-bit stereo fixture. Replace the payload with valid, very loud peaks.
  for (size_t i = 44; i + 1 < bytes.size(); i += 2) {
    auto const sample = static_cast<int16_t>(31000 * std::sin(static_cast<double>(i - 44) * .053));
    bytes[i] = static_cast<unsigned char>(sample);
    bytes[i + 1] =
        static_cast<unsigned char>(static_cast<uint32_t>(static_cast<uint16_t>(sample)) >> 8U);
  }
  auto const path = TestPath("protection-source.wav");
  WriteBytes(path, bytes);
  Track track;
  Check(ReadTrackInfo(path, track), "read protection source");
  return track;
}
// What the engine plays, from the first delivered source audio on.
std::vector<float> PlayBack(AudioEngine& engine, uint32_t frames) {
  std::vector<float> heard;
  std::array<float, 2048> block{};
  auto const readyBy = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (heard.size() < 40000 && std::chrono::steady_clock::now() < readyBy) {
    double const delivered = engine.renderedSeconds();
    engine.render(block.data(), frames);
    if (heard.empty() && engine.renderedSeconds() == delivered)
      Check(std::ranges::all_of(std::span(block).first(static_cast<size_t>(frames) * 2),
                                [](float x) { return x == 0; }),
            "initial buffering emits only silence");
    else
      heard.insert(heard.end(), block.begin(), block.begin() + static_cast<ptrdiff_t>(frames) * 2);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return heard;
}
void PlaybackMatchesExport() {
  auto const track = Fixture();
  for (auto const kind : {ProtectionKind::Off, ProtectionKind::Peak}) {
    for (float const speed : {1.0f, .85f, 1.25f}) {
      for (uint32_t const frames : {480u, 1024u}) {
        ExportOptions o;
        o.source = track;
        o.end = track.durationSec;
        o.speed = speed;
        o.pitch = speed;
        o.protection.kind = kind;
        o.protection.enabled = 63;
        std::vector<float> exported;
        ExportProgress progress;
        // Signalsmith infers intermediate source positions from each call's sizes.
        // Match the device's call boundaries to test the signal chain sample for sample.
        RenderExport(
            o, progress,
            [&](std::span<const float> block) {
              exported.insert(exported.end(), block.begin(), block.end());
            },
            frames);
        AudioEngine engine;
        engine.setVolume(1);
        engine.setSpeed(speed);
        engine.setPitch(speed);
        engine.setProtectionSettings(o.protection);
        Check(engine.init(true), "headless comparison starts");
        engine.load(track.path, track.durationSec, 0, true);
        auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (engine.loading() && std::chrono::steady_clock::now() < deadline)
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
        Check(!engine.loading() && engine.hasTrack(), "headless comparison loaded");
        std::vector<float> const heard = PlayBack(engine, frames);
        Check(heard.size() >= 40000, "comparison starts with delivered source audio");
        Check(engine.underruns() == 0, "comparison has no missing source frames");
        AudioProtection latency;
        latency.prepare(engine.sampleRate());
        size_t const delay = size_t{2} * latency.latency();
        // Skip the intentional startup fade, then compare samples, not loudness averages.
        for (size_t i = 2048; i < 16000; ++i)
          for (size_t channel = 0; channel < 2; ++channel)
            Near(heard.at((i + delay) * 2 + channel), exported.at(i * 2 + channel), 2e-5);
      }
    }
  }
}
void ProtectedSavedCopies() {
  auto const track = Fixture();
  for (auto const format : {ExportFormat::Flac, ExportFormat::Mp3}) {
    ExportOptions o;
    o.source = track;
    o.end = track.durationSec;
    o.speed = .85f;
    o.pitch = .85f;
    o.format = format;
    o.destination = TestPath(format == ExportFormat::Flac ? "protected.flac" : "protected.mp3");
    ExportProgress progress;
    auto const result = SaveAudioCopy(o, progress);
    Check(result.clippedSamples == 0, "protected encoding does not hard clip input");
    auto const decoder = CreateDecoderFor(result.path.wstring());
    Check(decoder->open(result.path.wstring(), 48000), "saved copy decodes");
    std::array<float, 4096> block{};
    std::vector<float> decoded;
    double energy = 0;
    while (auto const n = decoder->read(block.data(), block.size() / 2)) {
      decoded.insert(decoded.end(), block.begin(), block.begin() + static_cast<ptrdiff_t>(n * 2));
      for (size_t i = 0; i < n * 2; ++i) {
        Check(std::abs(block[i]) <= 1, "saved decoded samples fit full scale");
        energy += block[i] * block[i];
      }
    }
    Check(!decoder->readFailed() && energy > 100, "saved processed copy is complete and audible");
    if (format == ExportFormat::Flac) {
      std::vector<float> expected;
      RenderExport(o, progress, [&](std::span<const float> samples) {
        expected.insert(expected.end(), samples.begin(), samples.end());
      });
      Check(expected.size() == decoded.size(), "FLAC retains every processed frame");
      for (size_t i = 0; i < expected.size(); ++i)
        Near(decoded[i], expected[i], 2e-7);
    }
  }
}
void ReturnToNormal() {
  auto bytes = MakeWave(3);
  for (size_t i = 44; i + 1 < bytes.size(); i += 2) {
    int16_t const sample = 31000;
    bytes[i] = static_cast<unsigned char>(sample);
    bytes[i + 1] =
        static_cast<unsigned char>(static_cast<uint32_t>(static_cast<uint16_t>(sample)) >> 8U);
  }
  auto const path = TestPath("normal-return.wav");
  WriteBytes(path, bytes);
  AudioEngine engine;
  engine.setVolume(1);
  engine.setSpeed(.85f);
  engine.setPitch(.85f);
  Check(engine.init(true), "start return-to-Normal comparison");
  engine.load(PathToUtf8(path), 3, 0, true);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (engine.loading() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  Check(!engine.loading() && engine.hasTrack(), "return-to-Normal source loaded");
  std::array<float, 2048> block{};
  for (int i = 0; i < 8; ++i) {
    engine.render(block.data(), 1024);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  engine.setSpeed(1);
  engine.setPitch(1);
  for (int i = 0; i < 35; ++i) {
    engine.render(block.data(), 1024);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(engine.underruns() == 0, "return-to-Normal comparison has source data");
  for (float const sample : block)
    Near(sample, 31000.0 / 32768, 1e-7);
}
}  // namespace
std::span<const Case> AudioProtectionCases() {
  static const Case cases[] = {
      {.name = "transparent-stereo-peak-protection", .run = TransparentAndProtected},
      {.name = "mode-settings", .run = ModeSettings},
      {.name = "playback-matches-export", .run = PlaybackMatchesExport},
      {.name = "return-to-normal-transparent", .run = ReturnToNormal},
      {.name = "protected-saved-copies", .run = ProtectedSavedCopies}};
  return cases;
}
}  // namespace vw::tests
