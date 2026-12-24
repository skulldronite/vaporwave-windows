// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "playback/PlaybackQueue.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <vector>

namespace vw::tests {
namespace {

std::vector<TrackId> Ids(const PlaybackQueue& queue) {
  std::vector<TrackId> result;
  std::ranges::transform(queue.items(), std::back_inserter(result),
                         [&](const QueueItem& item) { return item.id; });
  return result;
}

uint64_t CurrentUid(const PlaybackQueue& queue) {
  Check(queue.current() >= 0 && queue.current() < queue.size(), "valid current occurrence");
  return queue.items()[static_cast<size_t>(queue.current())].uid;
}

void EmptyAndInvalidOperations() {
  PlaybackQueue queue(1);
  Check(queue.empty() && queue.current() == -1 && queue.currentId() == 0, "empty queue state");
  Check(!queue.next() && !queue.previous() && !queue.onTrackEnded(),
        "empty navigation does nothing");
  Check(!queue.jumpTo(-1) && !queue.jumpTo(0), "empty jump rejected");
  queue.move(0, 1);
  queue.remove(0);
  queue.clearUpcoming();
  queue.setShuffle(true);
  queue.setShuffle(false);
  Check(queue.empty(), "empty edits remain empty");
  queue.setQueue({10, 20}, -10);
  Check(queue.currentId() == 10, "negative initial position clamps to first");
  queue.setQueue({10, 20}, 10);
  Check(queue.currentId() == 20, "large initial position clamps to last");
  const auto before = Ids(queue);
  queue.move(-1, 0);
  queue.move(0, 2);
  queue.remove(-1);
  queue.remove(2);
  Check(!queue.jumpTo(2) && Ids(queue) == before, "invalid edits preserve queue");
  queue.setQueue({}, 100);
  Check(queue.empty() && queue.current() == -1, "empty replacement clears current");
}

void RepeatAndManualNavigation() {
  PlaybackQueue queue(2);
  queue.setQueue({10, 20, 30}, 1);
  queue.setRepeat(RepeatMode::Off);
  Check(queue.next() && queue.currentId() == 30, "manual next advances");
  Check(!queue.next() && !queue.onTrackEnded(), "repeat off stops at end");
  queue.setRepeat(RepeatMode::All);
  Check(queue.onTrackEnded() && queue.currentId() == 10, "repeat all wraps");
  queue.setRepeat(RepeatMode::One);
  Check(queue.onTrackEnded() && queue.currentId() == 10, "repeat one repeats automatically");
  Check(queue.next() && queue.currentId() == 20, "manual next skips despite repeat one");
  Check(queue.previous() && queue.currentId() == 10, "previous advances backwards");
  Check(!queue.previous(), "previous does not wrap at start");
  queue.setRepeat(RepeatMode::Off);
  Check(queue.cycleRepeat() == RepeatMode::All, "repeat cycle off to all");
  Check(queue.cycleRepeat() == RepeatMode::One, "repeat cycle all to one");
  Check(queue.cycleRepeat() == RepeatMode::Off, "repeat cycle one to off");
}

void DuplicateIdentitySurvivesShuffle() {
  for (uint32_t seed = 1; seed <= 32; ++seed) {
    PlaybackQueue queue(seed);
    const std::vector<TrackId> original{10, 20, 10, 30, 10};
    queue.setQueue(original, 2);
    const uint64_t uid = CurrentUid(queue);
    queue.setShuffle(true);
    Check(CurrentUid(queue) == uid, "shuffle preserves exact current duplicate");
    queue.setShuffle(false);
    Check(Ids(queue) == original && queue.current() == 2 && CurrentUid(queue) == uid,
          "unshuffle restores occurrence and original order");
    std::set<uint64_t> unique;
    for (const QueueItem& item : queue.items())
      Check(unique.insert(item.uid).second, "unique occurrence IDs");
  }
}

void ShuffleCyclesPreserveEveryOccurrence() {
  for (uint32_t seed = 1; seed <= 32; ++seed) {
    PlaybackQueue queue(seed);
    queue.setShuffle(true);
    queue.setQueue({10, 20, 10, 30, 40, 50}, 2);
    Check(queue.currentId() == 10 && queue.current() == 0, "chosen shuffled song starts first");
    queue.setRepeat(RepeatMode::Off);
    std::set<uint64_t> seen{CurrentUid(queue)};
    while (queue.onTrackEnded())
      Check(seen.insert(CurrentUid(queue)).second, "each occurrence once per cycle");
    Check(seen.size() == 6, "no shuffled occurrence lost");
    const uint64_t last = CurrentUid(queue);
    queue.setRepeat(RepeatMode::All);
    Check(queue.next() && CurrentUid(queue) != last,
          "new cycle avoids repeating last occurrence immediately");
    queue.setShuffle(false);
    Check(Ids(queue) == std::vector<TrackId>({10, 20, 10, 30, 40, 50}),
          "cycle retains original order data");
  }
}

void ShuffleNearTheEndStillShufflesEverything() {
  // 20 songs, playing the 18th: only 2 are left after it, but shuffle must not just play those
  bool anyEarlierSongNext = false;
  for (uint32_t seed = 1; seed <= 32; ++seed) {
    PlaybackQueue queue(seed);
    std::vector<TrackId> ids;
    for (TrackId id = 1; id <= 20; ++id)
      ids.push_back(id);
    queue.setQueue(ids, 17);
    const uint64_t uid = CurrentUid(queue);
    queue.setShuffle(true);
    Check(queue.current() == 0 && CurrentUid(queue) == uid,
          "the playing song stays and goes first");
    auto sorted = Ids(queue);
    std::ranges::sort(sorted);
    Check(sorted == ids, "every song is still in the queue once");
    Check(!queue.previous(), "nothing plays before the first shuffled song");
    if (queue.items()[1].id < 18) anyEarlierSongNext = true;
    queue.setShuffle(false);
    Check(Ids(queue) == ids && queue.current() == 17, "shuffle off restores order and position");
  }
  Check(anyEarlierSongNext, "songs from before the current one can come up next");
}

void UserQueueOrdering() {
  PlaybackQueue queue(3);
  queue.setQueue({1, 2, 3, 4}, 0);
  queue.addToQueue(90);
  queue.addToQueue(91);
  queue.playNext(80);
  const std::vector<TrackId> expected{1, 80, 90, 91, 2, 3, 4};
  Check(Ids(queue) == expected, "play next precedes additions in their insertion order");
  queue.setShuffle(true);
  Check(queue.items()[1].id == 80 && queue.items()[2].id == 90 && queue.items()[3].id == 91,
        "shuffle leaves manually queued items next");
  Check(queue.items()[1].userQueued && queue.items()[2].userQueued, "manual additions marked");
  queue.clear();
  queue.addToQueue(5);
  Check(queue.currentId() == 5 && queue.items()[0].userQueued, "add initializes an empty queue");
  queue.clear();
  queue.playNext(6);
  Check(queue.currentId() == 6 && queue.items()[0].userQueued, "play next initializes empty queue");
}

void ReorderAndRemovalPreserveOccurrence() {
  PlaybackQueue queue(4);
  queue.setQueue({1, 2, 1, 3, 4}, 2);
  const uint64_t uid = CurrentUid(queue);
  queue.move(0, 4);
  Check(CurrentUid(queue) == uid && queue.current() == 1,
        "moving across current adjusts its position");
  queue.move(4, 0);
  queue.move(2, 4);
  Check(CurrentUid(queue) == uid && queue.current() == 4,
        "moving current preserves its occurrence");
  queue.remove(0);
  Check(CurrentUid(queue) == uid && queue.current() == 3,
        "removing prior duplicate preserves current");
  queue.remove(queue.current());
  Check(queue.currentId() == 4 && queue.current() == 2,
        "removing final current falls back to remaining last");
  Check(queue.jumpTo(0), "jump to start");
  queue.clearUpcoming();
  Check(queue.size() == 1, "clear upcoming retains current and history");
  queue.remove(0);
  Check(queue.empty() && queue.current() == -1, "removing final item clears current");
}

void EveryMovePreservesCurrent() {
  for (int current = 0; current < 5; ++current)
    for (int from = 0; from < 5; ++from)
      for (int to = 0; to < 5; ++to) {
        PlaybackQueue queue(5);
        queue.setQueue({7, 7, 7, 7, 7}, current);
        const uint64_t uid = CurrentUid(queue);
        auto expected = queue.items();
        const QueueItem moved = expected[static_cast<size_t>(from)];
        expected.erase(expected.begin() + from);
        expected.insert(expected.begin() + to, moved);
        queue.move(from, to);
        Check(CurrentUid(queue) == uid, "all move directions retain current occurrence");
        for (size_t i = 0; i < expected.size(); ++i)
          Check(queue.items()[i].uid == expected[i].uid, "move matches requested occurrence order");
      }
}

std::set<uint64_t> Upcoming(const PlaybackQueue& queue) {
  std::set<uint64_t> result;
  for (int i = queue.current() + 1; i < queue.size(); ++i)
    result.insert(queue.items()[static_cast<size_t>(i)].uid);
  return result;
}

void ShuffleToggleNeverBringsBackHeardTracks() {
  for (uint32_t seed = 1; seed <= 32; ++seed) {
    PlaybackQueue queue(seed);
    queue.setShuffle(true);
    queue.setQueue({1, 2, 3, 4, 5, 6, 7, 8}, 0);
    queue.setRepeat(RepeatMode::Off);
    std::vector<uint64_t> heard{CurrentUid(queue)};
    for (int i = 0; i < 3; ++i) {
      Check(queue.next(), "shuffled queue advances");
      heard.push_back(CurrentUid(queue));
    }
    queue.setShuffle(false);
    queue.setShuffle(true);
    Check(queue.current() == 3 && CurrentUid(queue) == heard.back(), "current track keeps playing");
    for (size_t i = 0; i < heard.size(); ++i)
      Check(queue.items()[i].uid == heard[i], "heard tracks stay behind in the order heard");
    for (uint64_t const uid : heard)
      Check(!Upcoming(queue).contains(uid), "a heard track is not queued again");
    Check(Upcoming(queue).size() == 4, "every unheard track is still to come");
    queue.setQueue({1, 2, 3, 4, 5, 6, 7, 8}, 0);
    Check(Upcoming(queue).size() == 7, "a newly chosen list starts fresh");
  }
}

void RepeatAllPlaysJumpedOverTracksBeforeRepeating() {
  PlaybackQueue queue(6);
  queue.setShuffle(true);
  queue.setQueue({1, 2, 3, 4, 5}, 0);
  std::set<uint64_t> heard{CurrentUid(queue)};
  Check(queue.jumpTo(4), "jump to the last track");
  heard.insert(CurrentUid(queue));
  for (int i = 0; i < 3; ++i) {
    Check(queue.next(), "repeat all continues");
    Check(heard.insert(CurrentUid(queue)).second, "jumped over tracks come before any repeat");
  }
  Check(queue.next() && Upcoming(queue).size() == 4, "then a new round starts");
}

}  // namespace

std::span<const Case> QueueCases() {
  static const Case cases[] = {
      {.name = "empty-and-invalid", .run = EmptyAndInvalidOperations},
      {.name = "repeat-navigation", .run = RepeatAndManualNavigation},
      {.name = "duplicate-shuffle", .run = DuplicateIdentitySurvivesShuffle},
      {.name = "shuffle-cycles", .run = ShuffleCyclesPreserveEveryOccurrence},
      {.name = "shuffle-near-end", .run = ShuffleNearTheEndStillShufflesEverything},
      {.name = "user-queue-order", .run = UserQueueOrdering},
      {.name = "reorder-remove", .run = ReorderAndRemovalPreserveOccurrence},
      {.name = "all-move-directions", .run = EveryMovePreservesCurrent},
      {.name = "shuffle-memory", .run = ShuffleToggleNeverBringsBackHeardTracks},
      {.name = "shuffle-rounds", .run = RepeatAllPlaysJumpedOverTracksBeforeRepeating}};
  return cases;
}

}  // namespace vw::tests
