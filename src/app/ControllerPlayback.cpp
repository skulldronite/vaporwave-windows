// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "app/Controller.h"
#include "util/I18n.h"

#include <algorithm>
#include <iterator>
#include <ranges>

namespace vw {
bool Controller::restartWithoutDevice() {
  if (!m_audioMissing || !hasCur) return false;
  loadCurrent(true, audio.position());
  return true;
}

void Controller::togglePlay() {
  if (restartWithoutDevice()) return;
  if (!hasCur) {
    if (!queue.empty())
      loadCurrent(true);
    else if (snap && !snap->tracks.empty()) {
      std::vector<TrackId> ids;
      std::ranges::transform(snap->tracks, std::back_inserter(ids),
                             [&](const auto& t) { return t.id; });
      playIds(ids, 0, false);
    }
    return;
  }
  if (!audio.playing() && audio.duration() > 0 && audio.position() >= audio.duration() - 0.25)
    audio.seek(0);
  audio.togglePlay();
}

void Controller::nextTrack() {
  if (queue.next()) {
    ++queueSerial;
    loadCurrent(true);
  }
}

void Controller::prevTrack() {
  if (audio.position() > 3.0 || !queue.previous()) {
    audio.seek(0);
    if (!restartWithoutDevice()) audio.play();
    return;
  }
  ++queueSerial;
  loadCurrent(true);
}

void Controller::seekRelative(double sec) {
  if (!hasCur) return;
  audio.seek(std::clamp(audio.position() + sec, 0.0, std::max(0.0, audio.duration())));
}

void Controller::seekTo(double sec) {
  if (!hasCur) return;
  audio.seek(std::clamp(sec, 0.0, std::max(0.0, audio.duration())));
}

void Controller::queueTrack(TrackId id, bool playNext) {
  bool const wasEmpty = queue.empty();
  if (playNext)
    queue.playNext(id);
  else
    queue.addToQueue(id);
  ++queueSerial;
  if (wasEmpty) loadCurrent(false);
  toast(playNext ? Tr("Playing next") : Tr("Added to queue"));
}

void Controller::queueTracks(const std::vector<TrackId>& ids, bool playNext) {
  if (ids.empty()) return;
  bool const wasEmpty = queue.empty();
  if (playNext)
    for (const unsigned long long id : std::views::reverse(ids))
      queue.playNext(id);
  else
    for (TrackId const id : ids)
      queue.addToQueue(id);
  ++queueSerial;
  if (wasEmpty) loadCurrent(false);
  auto const count = static_cast<long long>(ids.size());
  toast(playNext ? TrN(count, "Playing next: {} song", "Playing next: {} songs")
                 : TrN(count, "Added to queue: {} song", "Added to queue: {} songs"));
}

void Controller::command(MediaCommand cmd) {
  switch (cmd) {
    case MediaCommand::Play:
      if (restartWithoutDevice()) break;
      if (hasCur)
        audio.play();
      else
        togglePlay();
      break;
    case MediaCommand::Pause:
      audio.pause();
      break;
    case MediaCommand::Toggle:
      togglePlay();
      break;
    case MediaCommand::Stop:
      audio.pause();
      audio.seek(0);
      break;
    case MediaCommand::Next:
      nextTrack();
      break;
    case MediaCommand::Prev:
      prevTrack();
      break;
    default:
      break;
  }
}

}  // namespace vw
