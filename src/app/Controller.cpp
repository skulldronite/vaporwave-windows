#include "app/Controller.h"

#include "library/TagReader.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <random>

namespace vw {
namespace fs = std::filesystem;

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
    Log("shutting down: audio underruns this session: %llu", (unsigned long long)audio.underruns());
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
        audio.setEqGain(i, s.eqGains[(size_t)i]);
    queue.setShuffle(s.shuffle);
    queue.setRepeat((RepeatMode)std::clamp(s.repeatMode, 0, 2));
}

void Controller::restoreLastSession() {
    const Settings& s = user.settings;
    if (!s.lastTrackId) return;
    Track t;
    if (!resolve(s.lastTrackId, t)) {
        if (s.lastTrackPath.empty() || !lib.openExternal(s.lastTrackPath, t)) return;
    }
    std::vector<TrackId> ids;
    int start = 0;
    if (t.fromLibrary) {
        for (size_t i = 0; i < snap->tracks.size(); ++i) {
            ids.push_back(snap->tracks[i].id);
            if (snap->tracks[i].id == t.id) start = (int)i;
        }
    } else {
        ids.push_back(t.id);
    }
    bool sh = queue.shuffle();
    queue.setShuffle(false);  // restore in list order, then re-apply shuffle for what comes next
    queue.setQueue(ids, start);
    queue.setShuffle(sh);
    ++queueSerial;
    loadCurrent(false, s.lastPositionSec);
}

std::vector<TrackId> Controller::idsOf(const std::vector<int>& idx) const {
    std::vector<TrackId> ids;
    ids.reserve(idx.size());
    for (int i : idx)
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
    playIds(idsOf(idx), std::clamp(startPos, 0, std::max(0, (int)idx.size() - 1)), shuffle);
}

void Controller::shuffleIndices(const std::vector<int>& idx) {
    if (idx.empty()) return;
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<int> d(0, (int)idx.size() - 1);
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
    for (int guard = 0; guard < 64; ++guard) {
        TrackId id = queue.currentId();
        if (!id) {
            hasCur = false;
            return;
        }
        Track t;
        if (resolve(id, t)) {
            cur = t;
            hasCur = true;
            found = true;
            break;
        }
        // The file vanished from the library (a rescan removed it): drop it from the queue and move on.
        queue.remove(queue.current());
        ++queueSerial;
        if (queue.empty()) {
            hasCur = false;
            return;
        }
    }
    if (!found) return;
    audio.load(cur.path, cur.durationSec, startSec, autoplay);
    lyrics = LoadLyrics(cur);
    Log("lyrics for '%s': hasTag=%d has=%d synced=%d lines=%zu plain=%zu", cur.title.c_str(), (int)cur.hasLyrics,
        (int)lyrics.has, (int)lyrics.synced, lyrics.lines.size(), lyrics.plain.size());
    m_playedSec = 0;
    m_credited = false;
    user.settings.lastTrackId = cur.id;
    user.settings.lastTrackPath = cur.fromLibrary ? std::string() : cur.path;
    user.settings.lastPositionSec = startSec;
    user.markDirty();
    ++trackSerial;
    if (m_smtc) {
        std::vector<uint8_t> cover = ReadCoverBytes(cur);
        if (cover.size() > 4 * 1024 * 1024) cover.clear();
        m_smtc->setTrack(cur, std::move(cover));
        m_smtc->setPlaying(autoplay);
    }
}

void Controller::togglePlay() {
    if (!hasCur) {
        if (!queue.empty())
            loadCurrent(true);
        else if (snap && !snap->tracks.empty()) {
            std::vector<TrackId> ids;
            for (auto& t : snap->tracks)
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
    bool wasEmpty = queue.empty();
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
    bool wasEmpty = queue.empty();
    if (playNext)
        for (auto it = ids.rbegin(); it != ids.rend(); ++it)
            queue.playNext(*it);
    else
        for (TrackId id : ids)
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
    RepeatMode r = queue.cycleRepeat();
    user.settings.repeatMode = (int)r;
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

void Controller::tick(double dt) {
    if (m_smtc) {
        MediaCommand c = m_smtc->poll();
        if (c != MediaCommand::None) command(c);
    }
    auto latest = lib.snapshot();
    if (latest != snap) {
        snap = latest;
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
    bool playing = audio.playing();
    if (playing && audio.position() > 1.0) m_failStreak = 0;
    if (playing != m_wasPlaying) {
        m_wasPlaying = playing;
        if (m_smtc && hasCur) m_smtc->setPlaying(playing);
        if (!playing) saveSession();
    }
    if (playing && hasCur) {
        m_playedSec += dt;
        double need = std::min(20.0, std::max(5.0, cur.durationSec * 0.5));
        if (!m_credited && m_playedSec >= need) {
            m_credited = true;
            user.recordPlay(cur.id);
            ++userSerial;
        }
        if (audio.position() - m_lastSavedPos > 10.0 || audio.position() < m_lastSavedPos) {
            m_lastSavedPos = audio.position();
            user.settings.lastPositionSec = m_lastSavedPos;
            user.markDirty();
        }
    }
    user.flushIfDue();
}

// -------------------------------------------------------------------------------------------------
// Files and folders
// -------------------------------------------------------------------------------------------------
void Controller::addLibraryFolder(const std::string& dir) {
    auto& folders = user.settings.folders;
    bool known = false;
    for (auto& f : folders)
        if (EqualsNoCase(f, dir)) known = true;
    if (!known) folders.push_back(dir);
    user.markDirty();
    lib.setFolders(folders);
    lib.rescan(false);
    toast("Scanning " + Narrow(PathFromUtf8(dir).filename().wstring()) + "...");
}

void Controller::removeLibraryFolder(const std::string& dir) {
    auto& folders = user.settings.folders;
    folders.erase(
        std::remove_if(folders.begin(), folders.end(), [&](const std::string& f) { return EqualsNoCase(f, dir); }),
        folders.end());
    user.markDirty();
    lib.setFolders(folders);
    lib.rescan(false);
}

void Controller::openPaths(const std::vector<std::string>& paths) {
    std::vector<std::string> files;
    for (const std::string& p : paths) {
        std::error_code ec;
        fs::path fp = PathFromUtf8(p);
        if (fs::is_directory(fp, ec)) {
            std::vector<std::string> inDir;
            for (auto it = fs::recursive_directory_iterator(fp, fs::directory_options::skip_permission_denied, ec);
                 !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
                std::wstring e = it->path().extension().wstring();
                for (auto& c : e)
                    c = (wchar_t)towlower(c);
                if (it->is_regular_file(ec) && IsPlayableExtension(e)) inDir.push_back(PathToUtf8(it->path()));
            }
            std::sort(inDir.begin(), inDir.end());
            files.insert(files.end(), inDir.begin(), inDir.end());
        } else {
            std::wstring e = fp.extension().wstring();
            for (auto& c : e)
                c = (wchar_t)towlower(c);
            if (IsPlayableExtension(e)) files.push_back(p);
        }
    }
    if (files.empty()) {
        if (!paths.empty()) toast("No playable audio files found");
        return;
    }
    std::string first = files[0];
    files.erase(files.begin());
    playExternal(first, files);
}

void Controller::playExternal(const std::string& path, const std::vector<std::string>& more) {
    Track t;
    if (!lib.openExternal(path, t)) {
        toast("Couldn't open that file");
        return;
    }
    user.addRecent(path, t.title, t.sizeBytes);
    ++userSerial;
    std::vector<TrackId> ids{t.id};
    for (const std::string& p : more) {
        Track x;
        if (lib.openExternal(p, x)) ids.push_back(x.id);
    }
    playIds(ids, 0, false);
    toast(ids.size() > 1 ? "Playing " + std::to_string(ids.size()) + " files" : "Playing " + t.title);
}

}  // namespace vw
