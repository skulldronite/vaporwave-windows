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
      {.name = "position-holds-seek-target", .run = PositionHoldsTheSeekTarget},
      {.name = "failed-load-recovery-restart", .run = FailedLoadAndRecovery},
      {.name = "bounds-rapid-loads", .run = ParameterBoundsAndRapidLoads},
      {.name = "effects-finite", .run = TempoPitchAndEqStayFinite}};
  return cases;
}

}  // namespace vw::tests
