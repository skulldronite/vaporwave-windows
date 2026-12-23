// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "audio/AudioEngine.h"
#include "audio/Decoder.h"
#include "util/Apartment.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <thread>

namespace vw::tests {
namespace {

void WaitLoaded(AudioEngine& audio) {
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (audio.loading() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  Check(!audio.loading(), "decoder finishes loading before deadline");
  Check(audio.hasTrack() && !audio.consumeLoadFailed(), "valid decoder is ready");
}

void DecoderStereoAndSeek() {
  auto const path = WriteWave("decoder-stereo.wav", 2);
  const ComApartment apartment;
  Check(apartment.ok(), "decoder COM apartment");
  auto const decoder = CreateDecoderFor(path.wstring());
  Check(decoder->open(path.wstring(), 48000), "open generated stereo PCM");
  Check(decoder->totalFrames() == 96000, "decoded duration in output frames");
  std::array<float, 512> start{}, afterSeek{};
  Check(decoder->read(start.data(), 256) == 256, "read exact first block");
  for (size_t i = 0; i < 256; ++i) {
    Near(start[i * 2], -start[i * 2 + 1], 0.000001);
    Check(std::abs(start[i * 2]) <= 0.251f, "decoded PCM amplitude");
  }
  Check(decoder->seek(48000), "seek in output-frame coordinates");
  Check(decoder->read(afterSeek.data(), 256) == 256, "read after seek");
  for (size_t i = 0; i < start.size(); ++i)
    Near(afterSeek[i], start[i], 0.0001);
  Check(decoder->seek(95990), "seek near end");
  Check(decoder->read(afterSeek.data(), 256) == 10, "short final read");
  Check(decoder->read(afterSeek.data(), 256) == 0, "end of file is stable");
}

void HeadlessPauseSeekAndEnd() {
  auto const path = WriteWave("engine-transport.wav", 1);
  AudioEngine audio;
  Check(audio.init(true), "headless engine initialization");
  audio.setVolume(1);
  audio.load(PathToUtf8(path), 1, 0, true);
  WaitLoaded(audio);
  std::array<float, 960> block{};
  bool heard = false;
  for (int i = 0; i < 10; ++i) {
    audio.render(block.data(), 480);
    heard =
        heard || std::ranges::any_of(block, [](float value) { return std::abs(value) > 0.01f; });
  }
  Check(heard && audio.position() > 0, "playback produces samples and advances");
  audio.pause();
  for (int i = 0; i < 4; ++i)
    audio.render(block.data(), 480);
  double const paused = audio.position();
  audio.render(block.data(), 480);
  Near(audio.position(), paused, 0);
  Check(std::ranges::all_of(block, [](float value) { return value == 0; }),
        "paused output settles to silence");
  audio.seek(0.8);
  audio.play();
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  bool ended = false;
  while (!ended && std::chrono::steady_clock::now() < deadline) {
    audio.render(block.data(), 480);
    ended = audio.consumeTrackEnded();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(ended && !audio.playing(), "seeked track ends exactly once");
  Near(audio.position(), 1, 0.0001);
  Check(!audio.consumeTrackEnded(), "end notification consumed");
}

void PausedPreviewReadiness() {
  auto const path = WriteWave("paused-preview.wav", 3);
  AudioEngine audio;
  Check(audio.init(true), "headless preview initialization");
  Check(!audio.readyToPlay(), "empty engine is not ready for handoff");
  audio.setVolume(1);
  audio.load(PathToUtf8(path), 3, .5, false);
  std::array<float, 960> block{};
  auto const wait = [&] {
    auto const until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!audio.readyToPlay() && std::chrono::steady_clock::now() < until) {
      audio.render(block.data(), 480);
      Check(std::ranges::all_of(block, [](float x) { return x == 0; }),
            "preparing preview never emits audio");
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    Check(audio.readyToPlay() && !audio.playing(), "paused preview buffers before handoff");
  };
  wait();
  Near(audio.position(), .5, 1e-6);
  audio.setSpeed(.85f);
  audio.setPitch(.85f);
  audio.seek(1.25);
  Check(!audio.readyToPlay(), "pending seek cannot hand off stale audio");
  wait();
  Near(audio.position(), 1.25, 1e-6);
  audio.play();
  bool heard = false;
  for (int i = 0; i < 8; ++i) {
    audio.render(block.data(), 480);
    heard |= std::ranges::any_of(block, [](float x) { return std::abs(x) > .01f; });
  }
  Check(heard && audio.underruns() == 0, "buffered processed preview starts without missing PCM");
}

// After a seek the reported position must never fall back to the old one while the audio thread is
// still moving there (the seek bar used to jump back for a moment).
void PositionHoldsTheSeekTarget() {
  auto const path = WriteWave("engine-seek-target.wav", 4);
  AudioEngine audio;
  Check(audio.init(true), "headless engine for seek target");
  audio.setVolume(1);
  audio.load(PathToUtf8(path), 4, 0, true);
  WaitLoaded(audio);
  std::array<float, 960> block{};
  for (int i = 0; i < 10; ++i)
    audio.render(block.data(), 480);
  Check(audio.position() < 0.5, "playback starts near the beginning");
  audio.seek(2.0);
  Check(audio.position() >= 2.0, "the target is reported at once");
  double lowest = 1e9;
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (audio.position() < 2.05 && std::chrono::steady_clock::now() < deadline) {
    lowest = std::min(lowest, audio.position());
    std::this_thread::sleep_for(std::chrono::milliseconds(3));  // the audio thread has not run yet
    audio.render(block.data(), 480);
    lowest = std::min(lowest, audio.position());
  }
  Check(lowest >= 2.0 - 0.001, "the old position never shows again after a seek");
  Check(audio.position() >= 2.05, "playback carries on from the target");
  audio.seek(0.5);
  audio.seek(3.0);  // a second seek before the first is applied: the last one wins
  Check(audio.position() >= 3.0, "the latest target is reported");
  while (audio.position() < 3.05 && std::chrono::steady_clock::now() < deadline) {
    Check(audio.position() >= 3.0 - 0.001, "no flash of the superseded target");
    audio.render(block.data(), 480);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(audio.position() >= 3.05, "playback carries on from the latest target");
}

std::filesystem::path WritePositionCodedWave(std::string_view name) {
  auto bytes = MakeWave(4);
  // Real WAV decoding: the first second is positive PCM, later audio is negative.
  // This identifies the source segment without depending on position() being right.
  for (size_t offset = 44; offset < bytes.size(); offset += 2) {
    int16_t const value = (offset - 44) / 4 < 48000 ? int16_t{8192} : int16_t{-8192};
    auto const bits = static_cast<uint16_t>(value);
    bytes[offset] = static_cast<uint8_t>(bits & 255u);
    bytes[offset + 1] = static_cast<uint8_t>(bits >> 8u);
  }
  auto const path = TestPath(name);
  WriteBytes(path, bytes);
  return path;
}

void RapidSeeksSelectTheCorrectAudio() {
  auto const path = WritePositionCodedWave("seek-position-coded.wav");
  AudioEngine audio;
  Check(audio.init(true), "headless PCM seek engine");
  audio.setVolume(1);
  audio.load(PathToUtf8(path), 4, 0, true);
  WaitLoaded(audio);
  std::array<float, 960> block{};
  for (int i = 0; i < 10; ++i)
    audio.render(block.data(), 480);
  for (int attempt = 0; attempt < 200; ++attempt) {
    audio.seek(0.5);
    std::this_thread::yield();
    audio.seek(3.0);
    // Each command must complete. An aggregate budget for 200 decoder wakeups
    // would test machine scheduling load rather than seek synchronization.
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    bool heard = false;
    while (!heard && std::chrono::steady_clock::now() < deadline) {
      Check(audio.position() >= 3.0, "latest seek position never regresses under repeated seeks");
      audio.render(block.data(), 480);
      Check(std::ranges::none_of(block, [](float v) { return v > 0.001f; }),
            "superseded positive PCM never reaches the output after the latest seek");
      heard = std::ranges::any_of(block, [](float v) { return v < -0.1f; });
      if (!heard) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    Check(heard, "latest seek produces negative PCM before its deadline, attempt " +
                     std::to_string(attempt));
    Check(audio.playing(), "latest seek retains playback intent");
    Check(!audio.consumeTrackEnded(), "latest seek has no false track end");
  }
}

void SeeksDuringRenderingSelectTheCorrectAudio() {
  auto const path = WritePositionCodedWave("concurrent-seek-pcm.wav");
  AudioEngine audio;
  Check(audio.init(true), "concurrent headless seek engine");
  audio.setVolume(1);
  audio.load(PathToUtf8(path), 4, 0, true);
  WaitLoaded(audio);
  std::atomic<uint64_t> commandVersion{0}, correctBlocks{0};
  std::atomic<bool> wrongAudio{false};
  std::jthread callback([&](const std::stop_token& stop) {
    std::array<float, 960> block{};
    while (!stop.stop_requested()) {
      uint64_t const before = commandVersion.load();
      audio.render(block.data(), 480);
      // Only inspect blocks with no overlapping UI command. Pending commands may
      // produce silence, but never audio belonging to the superseded segment.
      if (before > 0 && !(before & 1U) && commandVersion.load() == before) {
        if (std::ranges::any_of(block, [](float v) { return v > 0.001f; })) wrongAudio = true;
        if (std::ranges::any_of(block, [](float v) { return v < -0.1f; })) ++correctBlocks;
      }
      std::this_thread::sleep_for(std::chrono::microseconds(250));
    }
  });
  for (int i = 0; i < 250; ++i) {
    ++commandVersion;
    audio.seek(0.5);
    std::this_thread::yield();
    audio.seek(3.0);
    ++commandVersion;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    Check(audio.position() >= 3.0, "UI sees the latest seek while the callback runs concurrently");
  }
  // Repeated commands can legitimately keep the lookahead buffers empty. Keep
  // checking every stable callback for stale PCM, then require fresh correct PCM
  // after the final command has had a bounded opportunity to fill the pipeline.
  uint64_t const beforeSettling = correctBlocks.load();
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (correctBlocks.load() <= beforeSettling && !wrongAudio.load() &&
         std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  callback.request_stop();
  callback.join();
  Check(!wrongAudio.load() && correctBlocks.load() > beforeSettling,
        "concurrent callback outputs the correct segment without superseded audio: wrong=" +
            std::to_string(static_cast<int>(wrongAudio.load())) + ", during=" +
            std::to_string(beforeSettling) + ", after=" + std::to_string(correctBlocks.load()));
}

void EpochPublicationIsCoherent() {
  AudioEpochMailbox mailbox;
  std::atomic<bool> done{false};
  std::jthread producer([&] {
    for (uint64_t id = 1; id <= 100000; ++id)
      mailbox.publish({.generation = id,
                       .start = id * 2,
                       .seekId = id * 3,
                       .serial = id * 4,
                       .eof = id * 5,
                       .base = static_cast<double>(id)});
    done = true;
  });
  while (!done.load()) {
    AudioEpoch value;
    if (!mailbox.tryRead(value) || value.generation == 0) continue;
    Check(value.start == value.generation * 2 && value.seekId == value.generation * 3 &&
              value.serial == value.generation * 4 && value.eof == value.generation * 5 &&
              value.base == static_cast<double>(value.generation),
          "epoch, audio boundary, seek acknowledgement and EOF belong to one publication");
  }
  producer.join();
  AudioEpoch last;
  Check(mailbox.tryRead(last) && last.generation == 100000 && last.start == 200000 &&
            last.seekId == 300000 && last.serial == 400000 && last.eof == 500000 &&
            last.base == 100000,
        "final complete epoch publication remains readable");
}

void FailedLoadAndRecovery() {
  AudioEngine audio;
  Check(audio.init(true), "headless engine for failure recovery");
  audio.load(PathToUtf8(TestPath("absent.wav")), 10, 0, true);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (audio.loading() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  Check(audio.consumeLoadFailed(), "load failure is delivered");
  Check(!audio.consumeLoadFailed(), "failure is delivered exactly once");
  Check(!audio.hasTrack() && !audio.playing(), "failed track cannot play");
  auto const path = WriteWave("recovered.wav");
  audio.load(PathToUtf8(path), 1, 0, true);
  WaitLoaded(audio);
  audio.clear();
  std::array<float, 960> block{};
  for (int i = 0; i < 4; ++i)
    audio.render(block.data(), 480);
  Check(!audio.hasTrack() && !audio.playing() && !audio.consumeLoadFailed(),
        "clear is not a failed load");
  Near(audio.duration(), 0, 0);
  audio.shutdown();
  Check(audio.init(true, 44100), "same engine can restart at a different rate");
  Check(audio.sampleRate() == 44100 && !audio.hasTrack() && audio.position() == 0,
        "restart has no stale state");
  audio.render(block.data(), 480);
  Check(std::ranges::all_of(block, [](float value) { return value == 0; }),
        "restarted engine starts silent");
}

void ParameterBoundsAndRapidLoads() {
  AudioEngine audio;
  Check(!audio.init(true, 0) && !audio.init(true, 1), "invalid sample rates rejected");
  Check(audio.init(true), "valid init after invalid rate");
  audio.setVolume(2);
  audio.setSpeed(-1);
  audio.setPitch(8);
  audio.setEqGain(2, 50);
  Near(audio.volume(), 1, 0);
  Near(audio.speed(), 0.25, 0);
  Near(audio.pitch(), 2, 0);
  Near(audio.eqGain(2), 12, 0);
  float const nan = std::numeric_limits<float>::quiet_NaN();
  audio.setVolume(nan);
  audio.setSpeed(nan);
  audio.setPitch(nan);
  audio.setEqGain(2, nan);
  Near(audio.volume(), 1, 0);
  Near(audio.speed(), 0.25, 0);
  Near(audio.pitch(), 2, 0);
  Near(audio.eqGain(2), 12, 0);
  auto const path = WriteWave("rapid.wav", 2);
  for (int i = 0; i < 40; ++i) {
    audio.load(PathToUtf8(TestPath("absent.wav")), 999, 0, true);
    audio.clear();
    audio.load(PathToUtf8(path), 2, 0, false);
  }
  WaitLoaded(audio);
  Check(!audio.playing(), "latest paused load owns playback state");
  Near(audio.duration(), 2, 0.001);
  audio.seek(std::numeric_limits<double>::quiet_NaN());
  Check(std::isfinite(audio.position()), "invalid seek cannot poison transport");
}

void PassiveSpectrumCoexistsWithVisualizer() {
  auto wave = MakeWave(4);
  // The common fixture is antiphase stereo. Use dual mono for spectrum assertions.
  for (size_t offset = 44; offset + 3 < wave.size(); offset += 4) {
    wave[offset + 2] = wave[offset];
    wave[offset + 3] = wave[offset + 1];
  }
  auto const path = TestPath("passive-spectrum.wav");
  WriteBytes(path, wave);
  AudioEngine audio;
  Check(audio.init(true), "passive spectrum engine");
  audio.load(PathToUtf8(path), 4, 0, true);
  WaitLoaded(audio);
  std::array<float, 2048> block{};
  std::array<float, 256> network{};
  std::array<float, 5> icon{};
  auto const initial = audio.networkSpectrum(network.data(), 256);
  for (int i = 0; i < 40; ++i) {
    // Model an active subscriber even when software-rendered tests run slowly.
    audio.networkSpectrum(network.data(), 256);
    audio.playbackSpectrum(icon.data(), 5);
    audio.render(block.data(), 1024);
  }
  audio.playbackSpectrum(icon.data(), 5);
  auto const measured = audio.networkSpectrum(network.data(), 256);
  Check(measured > initial, "passive icon does not cancel the active network analyser");
  Check(*std::ranges::max_element(icon) > 0.1f, "five icon bands contain actual audio energy");
  Check(*std::ranges::max_element(network) > 0.1f,
        "network bands remain live alongside icon reads");
  std::this_thread::sleep_for(std::chrono::milliseconds(550));
  // Keep only the passive subscriber alive. Network analysis should expire once.
  for (int i = 0; i < 20; ++i) {
    audio.playbackSpectrum(icon.data(), 5);
    audio.render(block.data(), 1024);
  }
  auto const stopped = audio.networkSpectrum(network.data(), 256);
  Check(stopped == measured + 2, "unused network FFT stops despite ongoing icon reads");
  Check(std::ranges::all_of(network, [](float value) { return value == 0; }),
        "expired network publication is cleared");
}

void TempoPitchAndEqStayFinite() {
  auto const path = WriteWave("effects.wav", 2);
  AudioEngine audio;
  Check(audio.init(true), "headless effects engine");
  audio.load(PathToUtf8(path), 2, 0, true);
  WaitLoaded(audio);
  std::array<float, 2048> block{};
  for (float const speed : {0.25f, 0.85f, 1.0f, 1.25f, 2.5f}) {
    audio.setSpeed(speed);
    audio.setPitch(speed < 1 ? 0.5f : 2.0f);
    audio.setEqEnabled(true);
    for (int band = 0; band < AudioEngine::kEqBands; ++band)
      audio.setEqGain(band, band % 2 != 0 ? -12.0f : 12.0f);
    for (int i = 0; i < 8; ++i) {
      audio.render(block.data(), 1024);
      Check(std::ranges::all_of(
                block, [](float value) { return std::isfinite(value) && std::abs(value) <= 1; }),
            "every output frame remains finite and limited across effects");
    }
  }
}

}  // namespace

std::span<const Case> AudioEngineCases() {
  static const Case cases[] = {
      {.name = "decoder-stereo-seek", .run = DecoderStereoAndSeek},
      {.name = "headless-transport", .run = HeadlessPauseSeekAndEnd},
      {.name = "paused-preview-readiness", .run = PausedPreviewReadiness},
      {.name = "position-holds-seek-target", .run = PositionHoldsTheSeekTarget},
      {.name = "rapid-seeks-correct-audio", .run = RapidSeeksSelectTheCorrectAudio},
      {.name = "epoch-publication-coherent", .run = EpochPublicationIsCoherent},
      {.name = "seek-during-render-correct-audio",
       .run = SeeksDuringRenderingSelectTheCorrectAudio},
      {.name = "failed-load-recovery-restart", .run = FailedLoadAndRecovery},
      {.name = "bounds-rapid-loads", .run = ParameterBoundsAndRapidLoads},
      {.name = "passive-spectrum-coexistence", .run = PassiveSpectrumCoexistsWithVisualizer},
      {.name = "effects-finite", .run = TempoPitchAndEqStayFinite}};
  return cases;
}

}  // namespace vw::tests
