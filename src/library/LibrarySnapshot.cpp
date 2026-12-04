#include "library/Library.h"
#include "util/Text.h"

#include <algorithm>
#include <map>
#include <unordered_set>
#include <utility>

namespace vw {

// -------------------------------------------------------------------------------------------------
// Snapshot building
// -------------------------------------------------------------------------------------------------
namespace {

int PickCover(const std::vector<Track>& tracks, const std::vector<int>& idx) {
    int best = -1;
    for (int const i : idx) {
        const Track& t = tracks[static_cast<size_t>(i)];
        if (!t.cover.valid()) continue;
        if (best < 0 || (t.trackNo > 0 && (tracks[static_cast<size_t>(best)].trackNo == 0 ||
                                           t.trackNo < tracks[static_cast<size_t>(best)].trackNo)))
            best = i;
    }
    return best;
}

}  // namespace

std::shared_ptr<LibrarySnapshot> BuildSnapshot(std::vector<Track> tracks, uint64_t version) {
    auto snap = std::make_shared<LibrarySnapshot>();
    snap->version = version;
    snap->tracks = std::move(tracks);
    auto& T = snap->tracks;
    std::ranges::sort(T, [](const Track& a, const Track& b) { return a.path < b.path; });
    std::unordered_set<TrackId> seen;
    std::erase_if(T, [&](const Track& track) { return !seen.insert(track.id).second; });
    snap->byId.reserve(T.size());
    for (size_t i = 0; i < T.size(); ++i)
        snap->byId[T[i].id] = static_cast<int>(i);

    std::unordered_map<std::string, int> albumIdx, artistIdx, genreIdx;
    for (int i = 0; std::cmp_less(i, T.size()); ++i) {
        const Track& t = T[static_cast<size_t>(i)];
        // Album
        auto ai = albumIdx.find(t.albumKey);
        if (ai == albumIdx.end()) {
            AlbumInfo a;
            a.name = t.album;
            a.artist = t.albumArtist.empty() ? t.primaryArtist : t.albumArtist;
            albumIdx[t.albumKey] = static_cast<int>(snap->albums.size());
            snap->albums.push_back(std::move(a));
            ai = albumIdx.find(t.albumKey);
        }
        AlbumInfo& A = snap->albums[static_cast<size_t>(ai->second)];
        A.tracks.push_back(i);
        A.duration += t.durationSec;
        A.latestAdded = std::max(A.latestAdded, t.dateAdded);
        if (A.year == 0 && t.year > 0) A.year = t.year;
        // Artist
        std::string const akey = Lower(t.primaryArtist);
        auto ri = artistIdx.find(akey);
        if (ri == artistIdx.end()) {
            ArtistInfo r;
            r.name = t.primaryArtist;
            artistIdx[akey] = static_cast<int>(snap->artists.size());
            snap->artists.push_back(std::move(r));
            ri = artistIdx.find(akey);
        }
        ArtistInfo& R = snap->artists[static_cast<size_t>(ri->second)];
        R.tracks.push_back(i);
        R.latestAdded = std::max(R.latestAdded, t.dateAdded);
        // Genres
        for (const std::string& g : t.genres) {
            std::string const gkey = Lower(g);
            auto gi = genreIdx.find(gkey);
            if (gi == genreIdx.end()) {
                GenreInfo gi2;
                gi2.name = g;
                genreIdx[gkey] = static_cast<int>(snap->genres.size());
                snap->genres.push_back(std::move(gi2));
                gi = genreIdx.find(gkey);
            }
            GenreInfo& G = snap->genres[static_cast<size_t>(gi->second)];
            G.tracks.push_back(i);
            G.latestAdded = std::max(G.latestAdded, t.dateAdded);
        }
    }
    // Album artist: "Various Artists" when the tracks of one album have several different artists.
    for (auto& a : snap->albums) {
        a.coverTrack = PickCover(T, a.tracks);
        if (!T[static_cast<size_t>(a.tracks[0])].albumArtist.empty()) continue;
        std::string const first = Lower(T[static_cast<size_t>(a.tracks[0])].primaryArtist);
        for (int const ti : a.tracks)
            if (Lower(T[static_cast<size_t>(ti)].primaryArtist) != first) {
                a.artist = "Various Artists";
                break;
            }
    }
    for (auto& r : snap->artists) {
        r.coverTrack = PickCover(T, r.tracks);
        std::map<std::string, int> albums;
        for (int const ti : r.tracks)
            albums[T[static_cast<size_t>(ti)].albumKey] = 1;
        r.albumCount = static_cast<int>(albums.size());
    }
    for (auto& g : snap->genres)
        g.coverTrack = PickCover(T, g.tracks);

    auto const byName = [](const auto& a, const auto& b) { return CompareNoCase(a.name, b.name) < 0; };
    std::sort(snap->albums.begin(), snap->albums.end(), byName);
    std::sort(snap->artists.begin(), snap->artists.end(), byName);
    std::sort(snap->genres.begin(), snap->genres.end(), byName);
    return snap;
}

}  // namespace vw
