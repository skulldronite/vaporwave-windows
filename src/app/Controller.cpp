#include "app/Controller.h"

#include "library/TagReader.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <random>
#include <ranges>

namespace vw {

Controller::Controller() = default;
Controller::~Controller() = default;

void Controller::init() {
    user.load();
    lib.setFolders(user.settings.folders);
    lib.loadCache();
    snap = lib.snapshot();
    ++libSerial;
    audio.init(false);
    applySettingsToEngine();
    restoreLastSession();
    lib.rescan(false);
}

void Controller::shutdown() {
    Log("shutting down: audio underruns this session: {}", static_cast<unsigned long long>(audio.underruns()));
    lib.cancelScan();
    saveSession();
    user.save();
    audio.shutdown();
}

void Controller::applySettingsToEngine() {
    const Settings& s = user.settings;
    audio.setVolume(s.volume);
    audio.setSpeed(s.speed);
    audio.setPitch(s.pitch);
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
    if ((!resolve(s.lastTrackId, t)) && (s.lastTrackPath.empty() || !lib.openExternal(s.lastTrackPath, t))) return;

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
    playIds(idsOf(idx), std::clamp(startPos, 0, std::max(0, static_cast<int>(idx.size()) - 1)), shuffle);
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
    audio.load(cur.path, cur.durationSec, startSec, autoplay);
    lyrics = LoadLyrics(cur);
    Log("lyrics for '{}': hasTag={} has={} synced={} lines={} plain={}", cur.title.c_str(),
        static_cast<int>(cur.hasLyrics), static_cast<int>(lyrics.has), static_cast<int>(lyrics.synced),
        lyrics.lines.size(), lyrics.plain.size());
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

void Controller::togglePlay() {
    if (!hasCur) {
        if (!queue.empty())
            loadCurrent(true);
        else if (snap && !snap->tracks.empty()) {
            std::vector<TrackId> ids;
            for (const auto& t : snap->tracks)
                ids.push_back(t.id);
            playIds(ids, 0, false);
        }
        return;
    }
    if (!audio.playing() && audio.duration() > 0 && audio.position() >= audio.duration() - 0.25) audio.seek(0);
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
        audio.play();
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
    toast(playNext ? "Playing next" : "Added to queue");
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
    toast(std::string(playNext ? "Playing next: " : "Added to queue: ") + std::to_string(ids.size()) +
          (ids.size() == 1 ? " song" : " songs"));
}

void Controller::command(MediaCommand cmd) {
    switch (cmd) {
    case MediaCommand::Play:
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

void Controller::tick(double) {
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
        toast("Couldn't play \"" + cur.title + "\"");
        if (m_failStreak < std::max(2, queue.size()) && queue.next()) {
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
    if (playing && hasCur && (audio.position() - m_lastSavedPos > 10.0 || audio.position() < m_lastSavedPos)) {
        m_lastSavedPos = audio.position();
        user.settings.lastPositionSec = m_lastSavedPos;
        user.markDirty();
    }
    user.flushIfDue();
}

}  // namespace vw
