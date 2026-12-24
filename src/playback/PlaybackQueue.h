// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "library/Track.h"

#include <cstdint>
#include <random>
#include <vector>

namespace vw {

enum class RepeatMode : std::uint8_t { Off = 0, All = 1, One = 2 };

struct QueueItem {
  TrackId id = 0;
  uint64_t uid = 0;         // identity of this queue slot (the same track can be queued twice)
  bool userQueued = false;  // put there through "Add to Queue" / "Play Next"
  double origSeq = 0;       // position in the original (unshuffled) list, used to undo shuffling
  uint64_t played = 0;      // when it was last the current track, 0 if not heard this round
};

// The queue is kept in *play order*: items[0..cur-1] are history, items[cur] is playing now, the
// rest is what comes next. Turning shuffle on keeps what was already heard behind the playing track
// and shuffles only the rest; turning it off restores the original order. The queue remembers what
// was heard until a new queue replaces it, or until a new round starts.
class PlaybackQueue {
 public:
  explicit PlaybackQueue(uint32_t seed = std::random_device{}()) : m_rng(seed) {}

  // Replaces the queue. `startIndex` is the track to play first (an index into `ids`).
  void setQueue(const std::vector<TrackId>& ids, int startIndex);
  void clear();

  [[nodiscard]] bool empty() const { return m_items.empty(); }
  [[nodiscard]] int size() const { return static_cast<int>(m_items.size()); }
  [[nodiscard]] int current() const { return m_cur; }
  [[nodiscard]] const std::vector<QueueItem>& items() const { return m_items; }
  [[nodiscard]] TrackId currentId() const {
    return m_cur >= 0 && m_cur < size() ? m_items[static_cast<size_t>(m_cur)].id : 0;
  }

  // Navigation. Each returns true when a (new or repeated) track should now be played.
  bool next();          // user pressed "next": wraps only with Repeat All
  bool previous();      // moves back one; false at the start (caller restarts the track)
  bool onTrackEnded();  // automatic advance: honours Repeat One / All / Off
  bool jumpTo(int pos);

  // Editing
  void addToQueue(
      TrackId id);  // plays after the current track, behind anything already added this way
  void playNext(TrackId id);  // plays immediately after the current track
  void move(int from, int to);
  void remove(int pos);
  void clearUpcoming();

  void setShuffle(bool on);
  [[nodiscard]] bool shuffle() const { return m_shuffle; }
  void setRepeat(RepeatMode r) { m_repeat = r; }
  [[nodiscard]] RepeatMode repeat() const { return m_repeat; }
  RepeatMode
  cycleRepeat();  // Off -> One -> All -> Off is the Android order; here Off -> All -> One -> Off

 private:
  void shuffleUpcoming();  // a new queue: the first track plays, the rest is shuffled
  void shuffleAll();       // heard tracks, then the current one, then the unheard ones shuffled
  void newRound();         // everything was heard: forget that and shuffle the lot again
  void markPlayed();       // the current track has now been heard
  void insertUserItem(TrackId id, int at);

  std::vector<QueueItem> m_items;
  int m_cur = -1;
  bool m_shuffle = false;
  RepeatMode m_repeat = RepeatMode::All;
  uint64_t m_nextUid = 1;
  uint64_t m_playStamp = 0;
  std::mt19937 m_rng;
};

}  // namespace vw
