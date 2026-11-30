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
        it.origSeq = (double)i;
        m_items.push_back(it);
    }
    if (ids.empty()) {
        m_cur = -1;
        return;
    }
    m_cur = std::clamp(startIndex, 0, (int)ids.size() - 1);
    if (m_shuffle) {
        // The chosen track plays first, everything else follows in random order.
        std::swap(m_items[0], m_items[(size_t)m_cur]);
        m_cur = 0;
        shuffleUpcoming();
    }
}

void PlaybackQueue::clear() {
    m_items.clear();
    m_cur = -1;
}

void PlaybackQueue::shuffleUpcoming() {
    if (m_cur < 0) return;
    // Items the user queued by hand stay right behind the current track; only the rest is shuffled.
    int begin = m_cur + 1;
    while (begin < size() && m_items[(size_t)begin].userQueued)
        ++begin;
    if (begin >= size()) return;
    std::shuffle(m_items.begin() + begin, m_items.end(), m_rng);
}

void PlaybackQueue::setShuffle(bool on) {
    if (on == m_shuffle) return;
    m_shuffle = on;
    if (m_items.empty()) return;
    if (on) {
        shuffleUpcoming();
    } else {
        uint64_t curUid = m_items[(size_t)m_cur].uid;
        std::stable_sort(m_items.begin(), m_items.end(),
                         [](const QueueItem& a, const QueueItem& b) { return a.origSeq < b.origSeq; });
        for (int i = 0; i < size(); ++i)
            if (m_items[(size_t)i].uid == curUid) {
                m_cur = i;
                break;
            }
    }
}

bool PlaybackQueue::next() {
    if (m_items.empty()) return false;
    if (m_cur + 1 < size()) {
        ++m_cur;
        return true;
    }
    if (m_repeat == RepeatMode::Off) return false;
    // Wrap to a new cycle (reshuffled when shuffle is on, avoiding an immediate repeat of the last track).
    if (m_shuffle && size() > 1) {
        QueueItem last = m_items.back();
        std::shuffle(m_items.begin(), m_items.end(), m_rng);
        if (m_items.front().uid == last.uid) std::swap(m_items.front(), m_items.back());
    } else {
        std::stable_sort(m_items.begin(), m_items.end(),
                         [](const QueueItem& a, const QueueItem& b) { return a.origSeq < b.origSeq; });
    }
    m_cur = 0;
    return true;
}

bool PlaybackQueue::onTrackEnded() {
    if (m_items.empty()) return false;
    if (m_repeat == RepeatMode::One) return true;
    if (m_cur + 1 < size()) {
        ++m_cur;
        return true;
    }
    if (m_repeat == RepeatMode::All) return next();
    return false;
}

bool PlaybackQueue::previous() {
    if (m_items.empty() || m_cur <= 0) return false;
    --m_cur;
    return true;
}

bool PlaybackQueue::jumpTo(int pos) {
    if (pos < 0 || pos >= size()) return false;
    m_cur = pos;
    return true;
}

void PlaybackQueue::insertUserItem(TrackId id, int at) {
    QueueItem it;
    it.id = id;
    it.uid = m_nextUid++;
    it.userQueued = true;
    it.origSeq = (at > 0 ? m_items[(size_t)at - 1].origSeq : 0.0) + 1e-4;
    m_items.insert(m_items.begin() + at, it);
}

void PlaybackQueue::addToQueue(TrackId id) {
    if (m_items.empty()) {
        setQueue({id}, 0);
        m_items[0].userQueued = true;
        return;
    }
    int at = m_cur + 1;
    while (at < size() && m_items[(size_t)at].userQueued)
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
    QueueItem it = m_items[(size_t)from];
    m_items.erase(m_items.begin() + from);
    m_items.insert(m_items.begin() + to, it);
    if (m_cur == from)
        m_cur = to;
    else if (from < m_cur && to >= m_cur)
        --m_cur;
    else if (from > m_cur && to <= m_cur)
        ++m_cur;
    // A hand-moved item counts as hand-placed so shuffling leaves it alone.
    if (to > 0) m_items[(size_t)to].origSeq = m_items[(size_t)to - 1].origSeq + 1e-4;
}

void PlaybackQueue::remove(int pos) {
    if (pos < 0 || pos >= size()) return;
    m_items.erase(m_items.begin() + pos);
    if (m_items.empty()) {
        m_cur = -1;
        return;
    }
    if (pos < m_cur)
        --m_cur;
    else if (pos == m_cur && m_cur >= size())
        m_cur = size() - 1;
}

void PlaybackQueue::clearUpcoming() {
    if (m_cur < 0) return;
    m_items.resize((size_t)m_cur + 1);
}

RepeatMode PlaybackQueue::cycleRepeat() {
    m_repeat = m_repeat == RepeatMode::Off   ? RepeatMode::All
               : m_repeat == RepeatMode::All ? RepeatMode::One
                                             : RepeatMode::Off;
    return m_repeat;
}

}  // namespace vw
