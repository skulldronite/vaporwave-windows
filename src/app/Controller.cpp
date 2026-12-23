// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "app/Controller.h"

#include "library/TagReader.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <random>
#include <ranges>
#include <utility>

namespace vw {

void Controller::metadataChanged(const Track& track) {
  lib.metadataChanged(track);
  snap = lib.snapshot();
  ++libSerial;
  ++queueSerial;
  if (hasCur && cur.id == track.id) {
    cur = track;
    lyrics = LoadLyrics(cur);
    ++trackSerial;
    if (m_smtc != nullptr) m_smtc->setTrack(cur, ReadCoverBytes(cur));
  }
}

void Controller::trackDeleted(const Track& track, bool resume) {
  bool const wasCurrent = hasCur && cur.id == track.id;
  lib.forgetDeletedTrack(track.id);
  snap = lib.snapshot();
  ++libSerial;
  for (int i = queue.size(); i-- > 0;)
    if (queue.items()[static_cast<size_t>(i)].id == track.id) queue.remove(i);
  ++queueSerial;
  user.favourites.erase(track.id);
  user.stats.erase(track.id);
  user.removeRecent(track.path);
  for (auto& playlist : user.playlists) {
    std::erase(playlist.tracks, track.id);
    if (playlist.coverTrack == track.id) playlist.coverTrack = 0;
  }
  if (user.settings.lastTrackId == track.id) {
    user.settings.lastTrackId = 0;
    user.settings.lastTrackPath.clear();
    user.settings.lastPositionSec = 0;
  }
  notifyUserChanged();
  if (wasCurrent) {
    if (queue.empty())
      clearCurrent();
    else
      loadCurrent(resume);
  }
}

Controller::Controller() = default;
Controller::~Controller() = default;

void Controller::init(bool realLaunch) {
  user.load();
  if (realLaunch) user.initializeFirstLaunch();
  lib.setFolders(user.settings.folders);
  lib.loadCache();
  snap = lib.snapshot();
  ++libSerial;
  m_audioMissing = !openAudio();
  applySettingsToEngine();
  restoreLastSession();
  m_warnUnsaved = user.saveBlocked();
  // without the settings the folder list is unknown: keep the cached library as it is
  if (!user.saveBlocked()) lib.rescan(false);
}

void Controller::shutdown() {
  Log("shutting down: audio underruns this session: {}",
      static_cast<unsigned long long>(audio.underruns()));
  Log("audio protection engaged for {} output frames", audio.protectionFrames());
  lib.cancelScan();
  saveSession();
  CloseVisualizerSession(user.settings.visualizer);
  user.save();
  audio.shutdown();
}

void Controller::applySettingsToEngine() {
  const Settings& s = user.settings;
  audio.setVolume(s.volume);
  audio.setSpeed(s.speed);
  audio.setPitch(s.pitch);
  audio.setProtectionSettings(vw::Settings::protection());
  audio.setEqEnabled(s.eqEnabled);
  for (int i = 0; i < AudioEngine::kEqBands; ++i)
    audio.setEqGain(i, s.eqGains[static_cast<size_t>(i)]);
  queue.setShuffle(s.shuffle);
  queue.setRepeat(static_cast<RepeatMode>(std::clamp(s.repeatMode, 0, 2)));
}

void Controller::restoreLastSession() {
  const Settings& s = user.settings;
  if (s.lastTrackId == 0u) return;
  Track t;
  if ((!resolve(s.lastTrackId, t)) &&
      (s.lastTrackPath.empty() || !lib.openExternal(s.lastTrackPath, t)))
    return;

  std::vector<TrackId> ids;
  int start = 0;
  if (t.fromLibrary) {
    for (size_t i = 0; i < snap->tracks.size(); ++i) {
      ids.push_back(snap->tracks[i].id);
      if (snap->tracks[i].id == t.id) start = static_cast<int>(i);
    }
  } else {
    ids.push_back(t.id);
  }
  bool const sh = queue.shuffle();
  queue.setShuffle(false);  // restore in list order, then re-apply shuffle for what comes next
  queue.setQueue(ids, start);
  queue.setShuffle(sh);
  ++queueSerial;
  loadCurrent(false, s.lastPositionSec);
}

std::vector<TrackId> Controller::idsOf(const std::vector<int>& idx) const {
  std::vector<TrackId> ids;
  ids.reserve(idx.size());
  for (int const i : idx)
    if (const Track* t = trackAt(i)) ids.push_back(t->id);
  return ids;
}

void Controller::playIds(const std::vector<TrackId>& ids, int start, bool shuffle) {
  if (ids.empty()) return;
  if (shuffle && !queue.shuffle()) {
    queue.setShuffle(true);
    user.settings.shuffle = true;
    user.markDirty();
  }
  queue.setQueue(ids, start);
  ++queueSerial;
  loadCurrent(true);
}

void Controller::playIndices(const std::vector<int>& idx, int startPos, bool shuffle) {
  playIds(idsOf(idx), std::clamp(startPos, 0, std::max(0, static_cast<int>(idx.size()) - 1)),
          shuffle);
}

void Controller::shuffleIndices(const std::vector<int>& idx) {
  if (idx.empty()) return;
  static std::mt19937 rng{std::random_device{}()};
  std::uniform_int_distribution<int> d(0, static_cast<int>(idx.size()) - 1);
  playIndices(idx, d(rng), true);
}

void Controller::playQueuePosition(int pos) {
  if (queue.jumpTo(pos)) {
    ++queueSerial;
    loadCurrent(true);
  }
}

void Controller::loadCurrent(bool autoplay, double startSec) {
  bool found = false;
  // Each unsuccessful iteration removes one occurrence, so the queue itself bounds the search.
  while (!queue.empty()) {
    TrackId const id = queue.currentId();
    if (id == 0u) {
      clearCurrent();
      return;
    }
    Track t;
    if (resolve(id, t)) {
      cur = std::move(t);
      hasCur = true;
      found = true;
      break;
    }
    // The file vanished from the library (a rescan removed it): drop it from the queue and move on.
    queue.remove(queue.current());
    ++queueSerial;
    if (queue.empty()) {
      clearCurrent();
      return;
    }
  }
  if (!found) {
    clearCurrent();
    return;
  }
  if (autoplay && m_audioMissing) m_audioMissing = !openAudio();
  if (autoplay && m_audioMissing) {  // opening the device drops what was loaded before, so first
    autoplay = false;
    toast(Fmt("Couldn't play \"{}\"", cur.title));
  }
  audio.load(cur.path, cur.durationSec, startSec, autoplay);
  lyrics = LoadLyrics(cur);
  Log("lyrics for '{}': hasTag={} has={} synced={} lines={} plain={}", cur.title.c_str(),
      static_cast<int>(cur.hasLyrics), static_cast<int>(lyrics.has),
      static_cast<int>(lyrics.synced), lyrics.lines.size(), lyrics.plain.size());
  m_playedSec = 0;
  m_lastRenderedSec = audio.renderedSeconds();
  m_credited = false;
  user.settings.lastTrackId = cur.id;
  user.settings.lastTrackPath = cur.fromLibrary ? std::string() : cur.path;
  user.settings.lastPositionSec = startSec;
  user.markDirty();
  ++trackSerial;
  if (m_smtc != nullptr) {
    std::vector<uint8_t> cover = ReadCoverBytes(cur);
    if (cover.size() > size_t{4} * 1024 * 1024) cover.clear();
    m_smtc->setTrack(cur, std::move(cover));
    m_smtc->setPlaying(autoplay);
  }
}

void Controller::clearCurrent() {
  hasCur = false;
  cur = Track{};
  lyrics = Lyrics{};
  audio.clear();
  m_playedSec = 0;
  m_lastRenderedSec = audio.renderedSeconds();
  m_credited = false;
  m_lastSavedPos = 0;
  user.settings.lastTrackId = 0;
  user.settings.lastTrackPath.clear();
  user.settings.lastPositionSec = 0;
  user.markDirty();
  ++trackSerial;
  if (m_smtc != nullptr) m_smtc->clearTrack();
}

void Controller::setSmtc(Smtc* smtc) {
  m_smtc = smtc;
  if (smtc == nullptr) return;
  if (!hasCur) {
    smtc->clearTrack();
    return;
  }
  auto cover = ReadCoverBytes(cur);
  if (cover.size() > size_t{4} * 1024 * 1024) cover.clear();
  smtc->setTrack(cur, std::move(cover));
  smtc->setPlaying(audio.playing());
}

void Controller::setShuffle(bool on) {
  queue.setShuffle(on);
  user.settings.shuffle = on;
  user.markDirty();
  ++queueSerial;
}

RepeatMode Controller::cycleRepeat() {
  RepeatMode const r = queue.cycleRepeat();
  user.settings.repeatMode = static_cast<int>(r);
  user.markDirty();
  return r;
}

void Controller::setVolume(float v) {
  v = std::clamp(v, 0.0f, 1.0f);
  m_muted = false;
  audio.setVolume(v);
  user.settings.volume = v;
  user.markDirty();
}

void Controller::setMuted(bool m) {
  if (m == m_muted) return;
  m_muted = m;
  if (m) {
    m_preMuteVolume = audio.volume() > 0.01f ? audio.volume() : 0.85f;
    audio.setVolume(0);
  } else
    audio.setVolume(m_preMuteVolume);
}

void Controller::toggleFavourite(TrackId id) {
  user.toggleFavourite(id);
  ++userSerial;
}

void Controller::saveSession() {
  if (hasCur) {
    user.settings.lastPositionSec = audio.position();
    user.markDirty();
  }
}

void Controller::creditPlayback() {
  double const rendered = audio.renderedSeconds();
  double const elapsed = std::max(0.0, rendered - m_lastRenderedSec);
  m_lastRenderedSec = rendered;
  if (!hasCur) return;
  m_playedSec += elapsed;
  double const need = std::min(20.0, std::max(5.0, cur.durationSec * 0.5));
  if (!m_credited && m_playedSec >= need) {
    m_credited = true;
    user.recordPlay(cur.id);
    ++userSerial;
  }
}

void Controller::tick(double dt) {
  m_protectionLogTime += std::clamp(dt, 0.0, 1.0);
  if (m_protectionLogTime >= 5) {
    m_protectionLogTime = 0;
    uint64_t const frames = audio.protectionFrames();
    if (frames != m_lastProtectionFrames) {
      Log("audio protection active: new frames={}, speed={}, pitch={}, EQ headroom gain={}",
          frames - m_lastProtectionFrames, audio.speed(), audio.pitch(), audio.eqHeadroomGain());
      m_lastProtectionFrames = frames;
    }
  }
  audio.setProtectionSettings(vw::Settings::protection());
  if (std::exchange(m_warnUnsaved, false))  // here, once the window can show it
    toast(
        Tr("Your settings file is in use by another program, so changes will not be saved. "
           "Restart Vaporwave to try again."));
  creditPlayback();  // account for delivered audio before advancing an ended queue occurrence
  if (m_smtc != nullptr) {
    MediaCommand const c = m_smtc->poll();
    if (c != MediaCommand::None) command(c);
  }
  auto latest = lib.snapshot();
  if (latest != snap) {
    snap = std::move(latest);
    ++libSerial;
  }
  if (audio.consumeLoadFailed()) {
    ++m_failStreak;
    toast(Fmt("Couldn't play \"{}\"", cur.title));
    // a few in a row means something is wrong with all of them (an offline share): stop there
    if (m_failStreak < std::clamp(queue.size(), 2, 3) && queue.next()) {
      ++queueSerial;
      loadCurrent(true);
    } else
      m_failStreak = 0;
  }
  if (audio.consumeTrackEnded()) {
    if (queue.onTrackEnded()) {
      ++queueSerial;
      loadCurrent(true);
    } else
      audio.pause();
  }
  bool const playing = audio.playing();
  if (playing && audio.position() > 1.0) m_failStreak = 0;
  if (playing != m_wasPlaying) {
    m_wasPlaying = playing;
    if ((m_smtc != nullptr) && hasCur) m_smtc->setPlaying(playing);
    if (!playing) saveSession();
  }
  if (playing && hasCur &&
      (audio.position() - m_lastSavedPos > 10.0 || audio.position() < m_lastSavedPos)) {
    m_lastSavedPos = audio.position();
    user.settings.lastPositionSec = m_lastSavedPos;
    user.markDirty();
  }
  user.flushIfDue();
}

}  // namespace vw
