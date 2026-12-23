// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// UI-independent application logic: owns the audio engine, library, user data and queue, and
// orchestrates playback (load / next / previous / credit plays / session restore). The WinUI layer
// only reads state from here and calls its methods; everything runs on the UI thread.
#include "audio/AudioEngine.h"
#include "library/Library.h"
#include "library/Lyrics.h"
#include "library/UserData.h"
#include "platform/Smtc.h"
#include "playback/PlaybackQueue.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace vw {

class Controller {
 public:
  Controller();
  ~Controller();
  Controller(const Controller&) = delete;
  Controller& operator=(const Controller&) = delete;
  Controller(Controller&&) = delete;
  Controller& operator=(Controller&&) = delete;

  void init(bool realLaunch = false);  // loads data, starts audio/scan, restores the last track
  void shutdown();

  // Called regularly by the UI (about 30 times a second): polls the engine, advances the queue,
  // credits plays, flushes saved data.
  void tick(double dt);

  // Opens the sound device. Tests replace it to stand in for a machine without one.
  std::function<bool()> openAudio = [this] { return audio.init(false); };

  // state (read-only for the UI)
  AudioEngine audio;
  Library lib;
  UserData user;
  PlaybackQueue queue;
  std::shared_ptr<const LibrarySnapshot> snap;
  Track cur;
  bool hasCur = false;
  Lyrics lyrics;
  uint64_t trackSerial = 0;  // bumps every time a different/new track is loaded
  uint64_t queueSerial = 0;  // bumps whenever the queue changes
  uint64_t libSerial = 0;    // bumps whenever the library snapshot was replaced
  uint64_t userSerial =
      0;  // bumps on favourite / playlist / stats changes made through the controller

  // notifications
  std::function<void(const std::string&)> onToast;

  // actions
  void playIds(const std::vector<TrackId>& ids, int start, bool shuffle);
  void playIndices(const std::vector<int>& idx, int startPos, bool shuffle = false);
  void shuffleIndices(const std::vector<int>& idx);
  void playQueuePosition(int pos);
  void togglePlay();
  void nextTrack();
  void prevTrack();
  void seekRelative(double sec);
  void seekTo(double sec);
  void queueTrack(TrackId id, bool playNext);
  void queueTracks(const std::vector<TrackId>& ids, bool playNext);
  void command(MediaCommand cmd);
  void setSmtc(Smtc* smtc);

  void setShuffle(bool on);
  RepeatMode cycleRepeat();
  void setVolume(float v);
  void setMuted(bool m);
  bool muted() const { return m_muted; }
  void applySettingsToEngine();

  void toggleFavourite(TrackId id);
  void notifyUserChanged() {
    ++userSerial;
    user.markDirty();
  }

  // Opens files / folders dropped on the window or chosen in a dialog (plays the first, queues the
  // rest).
  void openPaths(const std::vector<std::string>& paths);
  void addLibraryFolder(const std::string& dir);
  void removeLibraryFolder(const std::string& dir);

  std::vector<TrackId> idsOf(const std::vector<int>& idx) const;
  bool resolve(TrackId id, Track& out) const { return lib.resolve(id, out); }
  const Track* trackAt(int snapIndex) const {
    return snap && snapIndex >= 0 && std::cmp_less(snapIndex, snap->tracks.size())
               ? &snap->tracks[static_cast<size_t>(snapIndex)]
               : nullptr;
  }
  void toast(const std::string& text) {
    if (onToast) onToast(text);
  }
  void saveSession();
  void metadataChanged(const Track& track);
  void trackDeleted(const Track& track, bool resume);

 private:
  void loadCurrent(bool autoplay, double startSec = 0.0);
  // When there is no sound device yet: tries again, reloading the current song, and returns true.
  bool restartWithoutDevice();
  void clearCurrent();
  void creditPlayback();
  void restoreLastSession();
  void playExternal(const std::string& path, const std::vector<std::string>& more);

  Smtc* m_smtc = nullptr;
  double m_playedSec = 0, m_lastRenderedSec = 0;
  bool m_credited = false;
  int m_failStreak = 0;
  double m_lastSavedPos = 0;
  bool m_muted = false;
  bool m_warnUnsaved = false;
  bool m_audioMissing = false;  // no sound device could be opened yet
  float m_preMuteVolume = 0.85f;
  bool m_wasPlaying = false;
  double m_protectionLogTime = 0;
  uint64_t m_lastProtectionFrames = 0;
};

}  // namespace vw
