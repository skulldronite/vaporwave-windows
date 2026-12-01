#include "library/UserData.h"

#include "json/json.hpp"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <utility>

namespace vw {

namespace fs = std::filesystem;
using nlohmann::json;

int64_t UserData::nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

namespace {

int64_t UnixNow() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

fs::path StatePath() {
    return AppDataDir() / L"state.json";
}

}  // namespace

void UserData::load() {
    std::ifstream f(StatePath(), std::ios::binary);
    if (!f) return;
    try {
        json j = json::parse(f);
        if (j.contains("settings")) {
            const json& s = j["settings"];
            Settings& st = settings;
            if (s.contains("appearance")) {
                st.appearance = std::clamp(s.value("appearance", st.appearance), 0, 2);
                st.oled = s.value("oled", st.oled);
                for (int m = 0; m < 2; ++m) {
                    st.colorKind[m] =
                        std::clamp(s.value((m != 0) ? "colorKindDark" : "colorKindLight", st.colorKind[m]), 0, 2);
                    const char* key = (m != 0) ? "customDark" : "customLight";
                    if (s.contains(key) && s[key].is_array() && s[key].size() == 3)
                        for (int i = 0; i < 3; ++i)
                            st.customRgb[m][i] = s[key][i].get<float>();
                }
            } else if (s.contains("themeMode")) {
                // settings from before System / Light / Dark: Neon, Dark, OLED, Light, Custom
                int const old = s.value("themeMode", 0);
                float acc[3] = {st.customRgb[1][0], st.customRgb[1][1], st.customRgb[1][2]};
                if (s.contains("customAccent") && s["customAccent"].is_array() && s["customAccent"].size() == 3)
                    for (int i = 0; i < 3; ++i)
                        acc[i] = s["customAccent"][i].get<float>();
                bool const light = old == 3 || (old == 4 && s.value("customLight", false));
                st.appearance = light ? 1 : 2;
                st.oled = old == 2;
                int const m = light ? 0 : 1;
                if (old == 0)
                    st.colorKind[1] = 1;                      // Neon
                else if (old == 1 || old == 2 || old == 4) {  // Dark / OLED / Custom used the picked colour
                    st.colorKind[m] = 2;
                    for (int i = 0; i < 3; ++i)
                        st.customRgb[m][i] = acc[i];
                }
            }
            st.artColors = s.value("artColors", st.artColors);
            st.barArtColors = s.value("barArtColors", st.barArtColors);
            st.skipSplash = s.value("skipSplash", st.skipSplash);
            st.volume = s.value("volume", st.volume);
            st.speed = s.value("speed", st.speed);
            st.pitch = s.value("pitch", st.pitch);
            st.linkSpeedPitch = s.value("linkSpeedPitch", st.linkSpeedPitch);
            st.eqEnabled = s.value("eqEnabled", st.eqEnabled);
            if (s.contains("eqGains") && s["eqGains"].is_array())
                for (size_t i = 0; i < st.eqGains.size() && i < s["eqGains"].size(); ++i)
                    st.eqGains[i] = s["eqGains"][i].get<float>();
            st.repeatMode = s.value("repeatMode", st.repeatMode);
            st.shuffle = s.value("shuffle", st.shuffle);
            if (s.contains("folders")) st.folders = s["folders"].get<std::vector<std::string>>();
            st.lastTrackId = s.value("lastTrackId", static_cast<uint64_t>(0));
            st.lastPositionSec = s.value("lastPositionSec", 0.0);
            st.lastTrackPath = s.value("lastTrackPath", "");
        }
        if (j.contains("favourites"))
            for (const auto& v : j["favourites"])
                favourites.insert(v.get<uint64_t>());
        if (j.contains("playlists"))
            for (const auto& p : j["playlists"]) {
                Playlist pl;
                pl.id = p.value("id", static_cast<uint64_t>(0));
                pl.name = p.value("name", "Playlist");
                pl.coverTrack = p.value("cover", static_cast<uint64_t>(0));
                pl.customArt = p.value("art", std::string());
                if (p.contains("tracks"))
                    for (const auto& v : p["tracks"])
                        pl.tracks.push_back(v.get<uint64_t>());
                if (pl.id != 0u) playlists.push_back(std::move(pl));
            }
        if (j.contains("stats"))
            for (const auto& s : j["stats"]) {
                PlayStat ps;
                ps.count = s.value("c", 0);
                ps.last = s.value("l", static_cast<int64_t>(0));
                stats[s.value("id", static_cast<uint64_t>(0))] = ps;
            }
        if (j.contains("recents"))
            for (const auto& r : j["recents"]) {
                RecentFile rf;
                rf.path = r.value("path", "");
                rf.title = r.value("title", "");
                rf.openedAt = r.value("at", static_cast<int64_t>(0));
                rf.sizeBytes = r.value("size", static_cast<uint64_t>(0));
                if (!rf.path.empty()) recents.push_back(std::move(rf));
            }
        if (j.contains("searchHistory")) searchHistory = j["searchHistory"].get<std::vector<std::string>>();
    } catch (const std::exception& e) {
        Log("state.json unreadable ({}); starting with defaults", e.what());
        // Keep the broken file around for inspection instead of silently overwriting it.
        f.close();  // Windows cannot rename the file while this input stream holds it open.
        std::error_code ec;
        fs::rename(StatePath(), AppDataDir() / L"state.json.broken", ec);
    }
}

void UserData::save() {
    json j;
    json s;
    const Settings& st = settings;
    s["appearance"] = st.appearance;
    s["oled"] = st.oled;
    s["colorKindLight"] = st.colorKind[0];
    s["colorKindDark"] = st.colorKind[1];
    s["customLight"] = {st.customRgb[0][0], st.customRgb[0][1], st.customRgb[0][2]};
    s["customDark"] = {st.customRgb[1][0], st.customRgb[1][1], st.customRgb[1][2]};
    s["artColors"] = st.artColors;
    s["barArtColors"] = st.barArtColors;
    s["skipSplash"] = st.skipSplash;
    s["volume"] = st.volume;
    s["speed"] = st.speed;
    s["pitch"] = st.pitch;
    s["linkSpeedPitch"] = st.linkSpeedPitch;
    s["eqEnabled"] = st.eqEnabled;
    s["eqGains"] = st.eqGains;
    s["repeatMode"] = st.repeatMode;
    s["shuffle"] = st.shuffle;
    s["folders"] = st.folders;
    s["lastTrackId"] = st.lastTrackId;
    s["lastPositionSec"] = st.lastPositionSec;
    s["lastTrackPath"] = st.lastTrackPath;
    j["settings"] = s;
    j["favourites"] = json::array();
    for (TrackId const id : favourites)
        j["favourites"].push_back(id);
    j["playlists"] = json::array();
    for (const Playlist& p : playlists) {
        json pj;
        pj["id"] = p.id;
        pj["name"] = p.name;
        pj["cover"] = p.coverTrack;
        pj["art"] = p.customArt;
        pj["tracks"] = p.tracks;
        j["playlists"].push_back(pj);
    }
    j["stats"] = json::array();
    for (auto& [id, ps] : stats)
        j["stats"].push_back({{"id", id}, {"c", ps.count}, {"l", ps.last}});
    j["recents"] = json::array();
    for (const RecentFile& r : recents)
        j["recents"].push_back({{"path", r.path}, {"title", r.title}, {"at", r.openedAt}, {"size", r.sizeBytes}});
    j["searchHistory"] = searchHistory;

    fs::path const tmp = AppDataDir() / L"state.json.tmp";
    {
        std::ofstream f(tmp, std::ios::binary);
        if (!f) {
            Log("cannot write state");
            return;
        }
        f << j.dump(1);
        f.flush();
        if (!f) {
            Log("cannot finish writing state.json");
            return;
        }
    }
    if (MoveFileExW(tmp.c_str(), StatePath().c_str(), DWORD{MOVEFILE_REPLACE_EXISTING}) == 0) {
        Log("cannot replace state.json");
        return;
    }
    m_dirty = false;
}

void UserData::flushIfDue() {
    if (m_dirty && nowMs() - m_dirtySince > 1500) save();
}

void UserData::toggleFavourite(TrackId id) {
    if (favourites.erase(id) == 0u) favourites.insert(id);
    markDirty();
}

uint64_t UserData::createPlaylist(const std::string& name) {
    Playlist p;
    p.id = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch())
            .count());
    for (const Playlist& e : playlists)
        if (e.id == p.id) ++p.id;
    p.name = Trim(name).empty() ? "New Playlist" : Trim(name);
    playlists.push_back(p);
    markDirty();
    return p.id;
}

Playlist* UserData::findPlaylist(uint64_t id) {
    for (Playlist& p : playlists)
        if (p.id == id) return &p;
    return nullptr;
}

namespace {

void RemoveArtFile(const std::string& path) {
    if (path.empty()) return;
    std::error_code ec;
    fs::remove(PathFromUtf8(path), ec);
}

}  // namespace

void UserData::setPlaylistImage(uint64_t id, const std::string& pngPath) {
    if (Playlist* p = findPlaylist(id)) {
        if (p->customArt != pngPath) RemoveArtFile(p->customArt);
        p->customArt = pngPath;
        p->coverTrack = 0;
        markDirty();
    }
}
void UserData::setPlaylistCover(uint64_t id, TrackId track) {
    if (Playlist* p = findPlaylist(id)) {
        RemoveArtFile(p->customArt);
        p->customArt.clear();
        p->coverTrack = track;
        markDirty();
    }
}
void UserData::clearPlaylistArt(uint64_t id) {
    if (Playlist* p = findPlaylist(id)) {
        RemoveArtFile(p->customArt);
        p->customArt.clear();
        p->coverTrack = 0;
        markDirty();
    }
}

void UserData::deletePlaylist(uint64_t id) {
    if (Playlist const* p = findPlaylist(id)) RemoveArtFile(p->customArt);
    playlists.erase(std::ranges::remove_if(playlists, [&](const Playlist& p) { return p.id == id; }).begin(),
                    playlists.end());
    markDirty();
}

void UserData::renamePlaylist(uint64_t id, const std::string& name) {
    if (Playlist* p = findPlaylist(id)) {
        if (!Trim(name).empty()) p->name = Trim(name);
        markDirty();
    }
}

bool UserData::addToPlaylist(uint64_t id, TrackId track) {
    Playlist* p = findPlaylist(id);
    if (p == nullptr) return false;
    if (std::ranges::find(p->tracks, track) != p->tracks.end()) return false;
    p->tracks.push_back(track);
    markDirty();
    return true;
}

void UserData::removeFromPlaylist(uint64_t id, size_t position) {
    Playlist* p = findPlaylist(id);
    if ((p == nullptr) || position >= p->tracks.size()) return;
    if (p->coverTrack == p->tracks[position]) p->coverTrack = 0;
    p->tracks.erase(p->tracks.begin() + static_cast<std::ptrdiff_t>(position));
    markDirty();
}

void UserData::movePlaylistTrack(uint64_t id, size_t from, size_t to) {
    Playlist* p = findPlaylist(id);
    if ((p == nullptr) || from >= p->tracks.size() || to >= p->tracks.size() || from == to) return;
    TrackId const t = p->tracks[from];
    p->tracks.erase(p->tracks.begin() + static_cast<std::ptrdiff_t>(from));
    p->tracks.insert(p->tracks.begin() + static_cast<std::ptrdiff_t>(to), t);
    markDirty();
}

bool UserData::playlistNameTaken(const std::string& name) const {
    std::string const n = Lower(Trim(name));
    return std::ranges::any_of(playlists, [&](const Playlist& p) { return Lower(p.name) == n; });
}

void UserData::recordPlay(TrackId id) {
    PlayStat& s = stats[id];
    s.count++;
    s.last = UnixNow();
    markDirty();
}

void UserData::addRecent(const std::string& path, const std::string& title, uint64_t sizeBytes) {
    recents.erase(std::ranges::remove_if(recents, [&](const RecentFile& r) { return r.path == path; }).begin(),
                  recents.end());
    RecentFile r;
    r.path = path;
    r.title = title;
    r.openedAt = UnixNow();
    r.sizeBytes = sizeBytes;
    recents.insert(recents.begin(), std::move(r));
    if (recents.size() > 20) recents.resize(20);
    markDirty();
}

void UserData::removeRecent(const std::string& path) {
    recents.erase(std::ranges::remove_if(recents, [&](const RecentFile& r) { return r.path == path; }).begin(),
                  recents.end());
    markDirty();
}

void UserData::addSearchHistory(const std::string& query) {
    std::string const q = Trim(query);
    if (q.empty()) return;
    std::string lq = Lower(q);
    searchHistory.erase(
        std::ranges::remove_if(searchHistory, [&](const std::string& s) { return Lower(s) == lq; }).begin(),
        searchHistory.end());
    searchHistory.insert(searchHistory.begin(), q);
    if (searchHistory.size() > 20) searchHistory.resize(20);
    markDirty();
}

void UserData::removeSearchHistory(const std::string& query) {
    searchHistory.erase(std::ranges::remove(searchHistory, query).begin(), searchHistory.end());
    markDirty();
}

// -------------------------------------------------------------------------------------------------
std::vector<int> RecentlyAddedTracks(const LibrarySnapshot& snap, size_t limit) {
    std::vector<int> idx;
    for (int i = 0; std::cmp_less(i, snap.tracks.size()); ++i)
        if (snap.tracks[static_cast<size_t>(i)].dateAdded > 0) idx.push_back(i);
    std::ranges::stable_sort(idx, [&](int a, int b) {
        return snap.tracks[static_cast<size_t>(a)].dateAdded > snap.tracks[static_cast<size_t>(b)].dateAdded;
    });
    if (idx.size() > limit) idx.resize(limit);
    return idx;
}

std::vector<int> MostPlayedTracks(const LibrarySnapshot& snap, const UserData& u, size_t limit) {
    std::vector<std::pair<double, int>> v;
    for (int i = 0; std::cmp_less(i, snap.tracks.size()); ++i) {
        auto const it = u.stats.find(snap.tracks[static_cast<size_t>(i)].id);
        if (it == u.stats.end() || it->second.count <= 0) continue;
        v.emplace_back(
            static_cast<double>(it->second.count) * std::max(1.0, snap.tracks[static_cast<size_t>(i)].durationSec), i);
    }
    std::ranges::stable_sort(v, [](auto& a, auto& b) { return a.first > b.first; });
    std::vector<int> out;
    for (size_t i = 0; i < v.size() && i < limit; ++i)
        out.push_back(v[i].second);
    return out;
}

std::vector<int> RecentlyPlayedTracks(const LibrarySnapshot& snap, const UserData& u, size_t limit) {
    std::vector<std::pair<int64_t, int>> v;
    for (int i = 0; std::cmp_less(i, snap.tracks.size()); ++i) {
        auto const it = u.stats.find(snap.tracks[static_cast<size_t>(i)].id);
        if (it == u.stats.end() || it->second.last <= 0) continue;
        v.emplace_back(it->second.last, i);
    }
    std::ranges::stable_sort(v, [](auto& a, auto& b) { return a.first > b.first; });
    std::vector<int> out;
    for (size_t i = 0; i < v.size() && i < limit; ++i)
        out.push_back(v[i].second);
    return out;
}

}  // namespace vw
