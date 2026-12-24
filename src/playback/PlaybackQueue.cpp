// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "playback/PlaybackQueue.h"

#include <algorithm>

namespace vw {

void PlaybackQueue::setQueue(const std::vector<TrackId>& ids, int startIndex) {
  m_items.clear();
  m_items.reserve(ids.size());
  for (size_t i = 0; i < ids.size(); ++i) {
    QueueItem it;
    it.id = ids[i];
    it.uid = m_nextUid++;
    it.origSeq = static_cast<double>(i);
    m_items.push_back(it);
  }
  if (ids.empty()) {
    m_cur = -1;
    return;
  }
  m_cur = std::clamp(startIndex, 0, static_cast<int>(ids.size()) - 1);
  if (m_shuffle) {
    // The chosen track plays first, everything else follows in random order.
    std::swap(m_items[0], m_items[static_cast<size_t>(m_cur)]);
    m_cur = 0;
    shuffleUpcoming();
  }
  markPlayed();
}

void PlaybackQueue::markPlayed() {
  if (m_cur >= 0 && m_cur < size()) m_items[static_cast<size_t>(m_cur)].played = ++m_playStamp;
}

void PlaybackQueue::clear() {
  m_items.clear();
  m_cur = -1;
}

void PlaybackQueue::shuffleUpcoming() {
  if (m_cur < 0) return;
  // Items the user queued by hand stay right behind the current track; only the rest is shuffled.
  int begin = m_cur + 1;
  while (begin < size() && m_items[static_cast<size_t>(begin)].userQueued)
    ++begin;
  if (begin >= size()) return;
  std::shuffle(m_items.begin() + begin, m_items.end(), m_rng);
}

void PlaybackQueue::shuffleAll() {
  if (m_cur < 0) return;
  // Items the user queued by hand stay right behind the current track.
  int last = m_cur + 1;
  while (last < size() && m_items[static_cast<size_t>(last)].userQueued)
    ++last;
  std::vector<QueueItem> others(m_items.begin(), m_items.begin() + m_cur);
  others.insert(others.end(), m_items.begin() + last, m_items.end());
  auto const unheard = std::ranges::stable_partition(others, [](const QueueItem& item) {
                         return item.played != 0;
                       }).begin();
  std::sort(others.begin(), unheard,
            [](const QueueItem& a, const QueueItem& b) { return a.played < b.played; });
  std::shuffle(unheard, others.end(), m_rng);
  std::vector<QueueItem> ordered(others.begin(), unheard);
  int const playing = static_cast<int>(ordered.size());
  ordered.insert(ordered.end(), m_items.begin() + m_cur, m_items.begin() + last);
  ordered.insert(ordered.end(), unheard, others.end());
  m_items = std::move(ordered);
  m_cur = playing;
}

void PlaybackQueue::newRound() {
  uint64_t const last = m_items[static_cast<size_t>(m_cur)].uid;
  for (QueueItem& item : m_items)
    item.played = 0;
  std::shuffle(m_items.begin(), m_items.end(), m_rng);
  if (m_items.front().uid == last) std::swap(m_items.front(), m_items.back());
  m_cur = 0;
}

void PlaybackQueue::setShuffle(bool on) {
  if (on == m_shuffle) return;
  m_shuffle = on;
  if (m_items.empty()) return;
  if (on) {
    shuffleAll();
  } else {
    uint64_t const curUid = m_items[static_cast<size_t>(m_cur)].uid;
    std::ranges::stable_sort(
        m_items, [](const QueueItem& a, const QueueItem& b) { return a.origSeq < b.origSeq; });
    for (int i = 0; i < size(); ++i)
      if (m_items[static_cast<size_t>(i)].uid == curUid) {
        m_cur = i;
        break;
      }
  }
}

bool PlaybackQueue::next() {
  if (m_items.empty()) return false;
  if (m_cur + 1 < size()) {
    ++m_cur;
  } else if (m_repeat == RepeatMode::Off) {
    return false;
  } else if (m_shuffle && size() > 1) {
    shuffleAll();  // tracks that were jumped over are still owed before anything repeats
    if (m_cur + 1 < size())
      ++m_cur;
    else
      newRound();
  } else {
    std::ranges::stable_sort(
        m_items, [](const QueueItem& a, const QueueItem& b) { return a.origSeq < b.origSeq; });
    m_cur = 0;
  }
  markPlayed();
  return true;
}

bool PlaybackQueue::onTrackEnded() {
  if (m_items.empty()) return false;
  if (m_repeat == RepeatMode::One) return true;
  if (m_cur + 1 >= size() && m_repeat == RepeatMode::Off) return false;
  return next();
}

bool PlaybackQueue::previous() {
  if (m_items.empty() || m_cur <= 0) return false;
  --m_cur;
  markPlayed();
  return true;
}

bool PlaybackQueue::jumpTo(int pos) {
  if (pos < 0 || pos >= size()) return false;
  m_cur = pos;
  markPlayed();
  return true;
}

void PlaybackQueue::insertUserItem(TrackId id, int at) {
  QueueItem it;
  it.id = id;
  it.uid = m_nextUid++;
  it.userQueued = true;
  it.origSeq = (at > 0 ? m_items[static_cast<size_t>(at) - 1].origSeq : 0.0) + 1e-4;
  m_items.insert(m_items.begin() + at, it);
}

void PlaybackQueue::addToQueue(TrackId id) {
  if (m_items.empty()) {
    setQueue({id}, 0);
    m_items[0].userQueued = true;
    return;
  }
  int at = m_cur + 1;
  while (at < size() && m_items[static_cast<size_t>(at)].userQueued)
    ++at;
  insertUserItem(id, at);
}

void PlaybackQueue::playNext(TrackId id) {
  if (m_items.empty()) {
    setQueue({id}, 0);
    m_items[0].userQueued = true;
    return;
  }
  insertUserItem(id, m_cur + 1);
}

void PlaybackQueue::move(int from, int to) {
  if (from < 0 || to < 0 || from >= size() || to >= size() || from == to) return;
  QueueItem const it = m_items[static_cast<size_t>(from)];
  m_items.erase(m_items.begin() + from);
  m_items.insert(m_items.begin() + to, it);
  if (m_cur == from)
    m_cur = to;
  else if (from < m_cur && to >= m_cur)
    --m_cur;
  else if (from > m_cur && to <= m_cur)
    ++m_cur;
  // A hand-moved item counts as hand-placed so shuffling leaves it alone.
  if (to > 0)
    m_items[static_cast<size_t>(to)].origSeq = m_items[static_cast<size_t>(to) - 1].origSeq + 1e-4;
}

void PlaybackQueue::remove(int pos) {
  if (pos < 0 || pos >= size()) return;
  m_items.erase(m_items.begin() + pos);
  if (m_items.empty()) {
    m_cur = -1;
    return;
  }
  if (pos < m_cur) {
    --m_cur;
  } else if (pos == m_cur) {
    m_cur = std::min(m_cur, size() - 1);
    markPlayed();
  }
}

void PlaybackQueue::clearUpcoming() {
  if (m_cur < 0) return;
  m_items.resize(static_cast<size_t>(m_cur) + 1);
}

RepeatMode PlaybackQueue::cycleRepeat() {
  switch (m_repeat) {
    case RepeatMode::Off:
      m_repeat = RepeatMode::All;
      break;
    case RepeatMode::All:
      m_repeat = RepeatMode::One;
      break;
    case RepeatMode::One:
      m_repeat = RepeatMode::Off;
      break;
  }
  return m_repeat;
}

}  // namespace vw
