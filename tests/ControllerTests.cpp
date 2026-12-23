// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "app/Controller.h"
#include "util/Text.h"

#include <array>
#include <chrono>
#include <thread>

namespace vw::tests {
namespace {

Track AddTrack(Controller& controller, std::string_view name) {
  auto const path = WriteWave(name);
  Track track;
  Check(controller.lib.openExternal(PathToUtf8(path), track), "open isolated controller track");
  return track;
}

void LongMissingPrefixAndEmptyRecovery() {
  Controller controller;
  Check(controller.audio.init(true), "headless controller audio");
  Track const valid = AddTrack(controller, "last-valid.wav");
  std::vector<TrackId> ids;
  for (TrackId id = 1; id <= 256; ++id)
    ids.push_back(id);
  ids.push_back(valid.id);
  controller.playIds(ids, 0, false);
  Check(controller.hasCur && controller.cur.id == valid.id && controller.queue.size() == 1,
        "more than 64 missing occurrences cannot strand valid playback");
  uint64_t const serial = controller.trackSerial;
  controller.playIds({11, 12, 13}, 0, false);
  Check(!controller.hasCur && controller.queue.empty() && !controller.audio.playing(),
        "missing-only queue stops");
  Check(controller.trackSerial > serial && !controller.lyrics.has && controller.cur.id == 0,
        "empty transition retires track identity and lyrics");
  Check(controller.user.settings.lastTrackId == 0 && controller.user.settings.lastPositionSec == 0,
        "empty transition cannot restore stale song next launch");
  controller.playIds({valid.id}, 0, false);
  Check(controller.hasCur && controller.cur.id == valid.id,
        "valid song recovers after empty queue");
}

void FailedDecoderAdvancesAndRepeatIsBounded() {
  Controller controller;
  Check(controller.audio.init(true), "headless failed-file controller");
  Track const valid = AddTrack(controller, "after-failure.wav");
  auto const broken = TestPath("unplayable.mp3");
  WriteText(broken, "not MPEG audio");
  Track invalid;
  Check(controller.lib.openExternal(PathToUtf8(broken), invalid),
        "tag-only file reaches decoder validation");
  controller.queue.setRepeat(RepeatMode::All);
  controller.playIds({invalid.id, valid.id}, 0, false);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (controller.cur.id != valid.id && std::chrono::steady_clock::now() < deadline) {
    controller.tick(0.01);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(controller.cur.id == valid.id, "failed decoder advances to valid song");
  controller.audio.pause();
  controller.queue.setRepeat(RepeatMode::One);
  controller.playIds({invalid.id}, 0, false);
  auto const failureDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (std::chrono::steady_clock::now() < failureDeadline) {
    controller.tick(0.01);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  Check(!controller.audio.playing() && !controller.audio.loading(),
        "single unplayable repeat stops retrying");
}

void UnplayableRunStopsAfterThree() {
  Controller controller;
  Check(controller.audio.init(true), "headless unplayable run");
  std::vector<TrackId> ids;
  for (int i = 0; i < 5; ++i) {
    auto const path = TestPath("unplayable-" + std::to_string(i) + ".mp3");
    WriteText(path, "not MPEG audio");
    Track track;
    Check(controller.lib.openExternal(PathToUtf8(path), track), "open unplayable file");
    ids.push_back(track.id);
  }
  controller.queue.setRepeat(RepeatMode::All);
  controller.playIds(ids, 0, false);
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (std::chrono::steady_clock::now() < deadline) {
    controller.tick(0.01);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  Check(controller.queue.current() == 2, "gives up on the third failure in a row");
}

void MissingSoundDeviceIsOpenedOnPlay() {
  WriteText(TestPath("state.json"), "{}");
  Controller controller;
  int attempts = 0;  // no device at start-up, nor at the first try to play
  controller.openAudio = [&] { return ++attempts > 2 && controller.audio.init(true); };
  controller.init();
  Track const track = AddTrack(controller, "waiting-for-device.wav");
  controller.playIds({track.id}, 0, false);
  Check(controller.hasCur && !controller.audio.playing() && attempts == 2,
        "without a device the song is selected but not shown as playing");
  controller.togglePlay();
  Check(attempts == 3 && controller.audio.playing(), "pressing play opens the device and plays");
  controller.togglePlay();
  controller.togglePlay();
  Check(attempts == 3, "an open device is not opened again");
  controller.lib.waitForScan();
}

void QueueOccurrenceAndMutePersistence() {
  Controller controller;
  Track const first = AddTrack(controller, "first-occurrence.wav");
  Track const second = AddTrack(controller, "second-occurrence.wav");
  controller.playIds({first.id, second.id, first.id}, 2, false);
  Check(controller.queue.current() == 2 && controller.cur.id == first.id,
        "duplicate occurrence stays selected");
  controller.setVolume(0.4f);
  controller.setMuted(true);
  Near(controller.audio.volume(), 0, 0);
  Near(controller.user.settings.volume, 0.4, 0.000001);
  controller.setMuted(false);
  Near(controller.audio.volume(), 0.4, 0.000001);
  controller.setVolume(0.2f);
  Check(!controller.muted(), "volume movement unmutes");
  controller.setSmtc(nullptr);
}

void ListeningClockIgnoresUiGaps() {
  Controller controller;
  Check(controller.audio.init(true), "headless listening clock");
  Track track;
  auto const path = WriteWave("listening-clock.wav", 10);
  Check(controller.lib.openExternal(PathToUtf8(path), track), "open listening-clock fixture");
  controller.playIds({track.id}, 0, false);
  controller.tick(3600);
  Check(!controller.user.stats.contains(track.id),
        "sleep/loading UI gap cannot count unheard playback");
  std::array<float, 960> pcm{};
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (controller.audio.renderedSeconds() < 6 && std::chrono::steady_clock::now() < deadline) {
    double const before = controller.audio.renderedSeconds();
    controller.audio.render(pcm.data(), 480);
    // Headless output has its own frame clock. Wait only when the decoder needs to refill;
    // sleeping per block couples simulated playback to Windows timer granularity.
    if (controller.audio.renderedSeconds() == before)
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(controller.audio.renderedSeconds() >= 6, "deliver six seconds of real source audio");
  controller.tick(0.001);
  Check(controller.user.stats.at(track.id).count == 1,
        "delivered audio counts independently of UI polling delay");
  controller.tick(3600);
  Check(controller.user.stats.at(track.id).count == 1,
        "later UI gap cannot credit the occurrence twice");
}

void DeletedTrackReferences() {
  Controller controller;
  Check(controller.audio.init(true), "headless deletion state");
  auto const first = AddTrack(controller, "deleted-reference.wav");
  auto const second = AddTrack(controller, "retained-reference.wav");
  controller.playIds({first.id, second.id, first.id}, 1, false);
  controller.user.favourites.insert(first.id);
  auto const playlistId = controller.user.createPlaylist("Deletion test");
  controller.user.addToPlaylist(playlistId, first.id);
  controller.user.addToPlaylist(playlistId, second.id);
  controller.user.findPlaylist(playlistId)->coverTrack = first.id;
  controller.trackDeleted(first, false);
  Check(controller.queue.size() == 1 && controller.cur.id == second.id,
        "all deleted occurrences disappear without changing unrelated playback");
  Check(!controller.user.isFavourite(first.id) &&
            controller.user.findPlaylist(playlistId)->tracks == std::vector<TrackId>{second.id} &&
            controller.user.findPlaylist(playlistId)->coverTrack == 0,
        "deleted references and cover choice are removed");
  Track absent;
  Check(!controller.resolve(first.id, absent), "deleted external track is no longer resolved");
  controller.trackDeleted(second, false);
  Check(!controller.hasCur && controller.queue.empty(),
        "deleting final current track clears playback");
  controller.lib.waitForScan();
}

}  // namespace

std::span<const Case> ControllerCases() {
  static const Case cases[] = {
      {.name = "deleted-track-references", .run = DeletedTrackReferences},
      {.name = "long-missing-prefix-empty-recovery", .run = LongMissingPrefixAndEmptyRecovery},
      {.name = "failed-decoder-bounded-repeat", .run = FailedDecoderAdvancesAndRepeatIsBounded},
      {.name = "unplayable-run-stops", .run = UnplayableRunStopsAfterThree},
      {.name = "missing-sound-device", .run = MissingSoundDeviceIsOpenedOnPlay},
      {.name = "occurrence-mute", .run = QueueOccurrenceAndMutePersistence},
      {.name = "listening-clock-ui-gaps", .run = ListeningClockIgnoresUiGaps}};
  return cases;
}

}  // namespace vw::tests
