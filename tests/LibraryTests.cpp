#include "TestSupport.h"
#include "library/Library.h"
#include "library/UserData.h"
#include "util/Text.h"

#include <algorithm>
#include <string>
#include <vector>

namespace vw::tests {
namespace {

Track MakeTrack(std::string path, std::string artist, std::string album) {
    Track track;
    track.path = std::move(path);
    track.title = "Song";
    track.artist = std::move(artist);
    track.album = std::move(album);
    FinalizeTrack(track);
    return track;
}

void TrackIdentityAndSearchKeys() {
    Track a = MakeTrack("C:\\Music\\A.FLAC", "Singer feat. Guest", "Record");
    Track b = MakeTrack("c:\\music\\a.flac", "Singer", "record");
    Check(a.id == b.id && a.id != 0, "track identity ignores path case");
    Check(a.primaryArtist == "Singer" && a.albumKey == b.albumKey, "featured guest does not split album");
    b.albumArtist = "Other";
    FinalizeTrack(b);
    Check(a.albumKey != b.albumKey, "different album owners remain distinct");
    a.title = "Night Song";
    a.format = "FLAC";
    FinalizeTrack(a);
    const std::string search = a.searchBlob;
    Check(search.find("night song") != std::string::npos && search.find("singer feat. guest") != std::string::npos &&
              search.find("record") != std::string::npos && search.find("flac") != std::string::npos,
          "search includes title, full artist credit, album and format in lowercase");
    const TrackId id = a.id;
    FinalizeTrack(a);
    Check(a.id == id && a.searchBlob == search, "finalization is repeatable");
    Track empty;
    empty.path = "C:\\missing.wav";
    FinalizeTrack(empty);
    Check(empty.title == "Unknown Title" && empty.artist == "Unknown Artist" && empty.album == "Unknown Album" &&
              empty.genres == std::vector<std::string>({"Unknown"}),
          "missing tags receive usable defaults");
}

void EmptySnapshot() {
    const auto snapshot = BuildSnapshot({}, 7);
    Check(snapshot->version == 7 && snapshot->tracks.empty() && snapshot->albums.empty() && snapshot->artists.empty() &&
              snapshot->genres.empty(),
          "empty snapshot preserves version without phantom groups");
    Check(snapshot->find(10) == nullptr && snapshot->indexOf(10) == -1, "unknown track lookup");
}

void GroupCountsAndCovers() {
    Track a = MakeTrack("C:\\a.flac", "Singer", "Record");
    a.durationSec = 60;
    a.trackNo = 2;
    a.year = 2020;
    a.dateAdded = 100;
    a.genreRaw = "Rock; Pop";
    a.genres.clear();
    a.cover.externalPath = "C:\\cover-a.png";
    FinalizeTrack(a);
    Track b = MakeTrack("C:\\b.flac", "SINGER feat. Guest", "RECORD");
    b.durationSec = 90;
    b.trackNo = 1;
    b.dateAdded = 200;
    b.cover.externalPath = "C:\\cover-b.png";
    const Track c = MakeTrack("C:\\c.flac", "Singer", "Other");
    const auto snapshot = BuildSnapshot({c, b, a}, 9);
    Check(snapshot->tracks[0].id == a.id && snapshot->tracks[1].id == b.id, "snapshot track order follows path");
    Check(snapshot->indexOf(b.id) == 1 && snapshot->find(b.id)->path == b.path, "lookup addresses sorted tracks");
    Check(snapshot->albums.size() == 2 && snapshot->artists.size() == 1 && snapshot->artists[0].albumCount == 2,
          "case and guest credits merge groups and count distinct albums");
    const auto album =
        std::ranges::find_if(snapshot->albums, [](const AlbumInfo& info) { return EqualsNoCase(info.name, "Record"); });
    Check(album != snapshot->albums.end(), "record album exists");
    Check(album->tracks.size() == 2 && album->year == 2020 && album->latestAdded == 200,
          "album aggregates tracks, year and newest date");
    Near(album->duration, 150, 0.000001);
    Check(snapshot->tracks[static_cast<size_t>(album->coverTrack)].id == b.id,
          "earliest numbered available cover wins");
    Check(snapshot->genres.size() == 4, "individual genres, combined genre and unknown group exist");
    Check(snapshot->artists[0].tracks.size() == 3 && snapshot->artists[0].latestAdded == 200,
          "artist aggregates every track and newest date");
}

void CompilationAlbumArtist() {
    Track a = MakeTrack("C:\\comp-a.mp3", "Alice", "Compilation");
    Track b = MakeTrack("C:\\comp-b.mp3", "Bob", "Compilation");
    a.albumArtist = "Various Artists";
    b.albumArtist = "Various Artists";
    FinalizeTrack(a);
    FinalizeTrack(b);
    const auto snapshot = BuildSnapshot({a, b}, 1);
    Check(snapshot->albums.size() == 1 && snapshot->albums[0].artist == "Various Artists" &&
              snapshot->albums[0].tracks.size() == 2 && snapshot->artists.size() == 2,
          "explicit album artist groups compilation while preserving performing artists");
}

void SpotlightOrderingAndLimits() {
    Track a = MakeTrack("C:\\a.mp3", "A", "One");
    Track b = MakeTrack("C:\\b.mp3", "A", "One");
    Track c = MakeTrack("C:\\c.mp3", "B", "Two");
    a.durationSec = 100;
    b.durationSec = 400;
    c.durationSec = 0;
    a.dateAdded = 100;
    b.dateAdded = 200;
    const auto snapshot = BuildSnapshot({c, a, b}, 1);
    UserData user;
    Check(MostPlayedTracks(*snapshot, user).empty() && RecentlyPlayedTracks(*snapshot, user).empty(),
          "no play history produces empty spotlights");
    user.stats[a.id] = {.count = 10, .last = 900};
    user.stats[b.id] = {.count = 3, .last = 800};
    user.stats[c.id] = {.count = 1, .last = 0};
    user.stats[999] = {.count = 1000, .last = 9999};
    Check(MostPlayedTracks(*snapshot, user) == std::vector<int>({1, 0, 2}),
          "most played ranks by count times duration and ignores missing IDs");
    Check(RecentlyPlayedTracks(*snapshot, user) == std::vector<int>({0, 1}), "recent plays rank by timestamp");
    Check(RecentlyAddedTracks(*snapshot) == std::vector<int>({1, 0}), "recent additions exclude absent dates");
    Check(MostPlayedTracks(*snapshot, user, 1) == std::vector<int>({1}), "most played respects limit");
    Check(RecentlyPlayedTracks(*snapshot, user, 1) == std::vector<int>({0}), "recent plays respect limit");
    Check(RecentlyAddedTracks(*snapshot, 1) == std::vector<int>({1}), "recent additions respect limit");
    Check(MostPlayedTracks(*snapshot, user, 0).empty() && RecentlyPlayedTracks(*snapshot, user, 0).empty() &&
              RecentlyAddedTracks(*snapshot, 0).empty(),
          "zero limits return no tracks");
}

}  // namespace

std::span<const Case> LibraryCases() {
    static const Case cases[] = {{.name = "identity-search-keys", .run = TrackIdentityAndSearchKeys},
                                 {.name = "empty-snapshot", .run = EmptySnapshot},
                                 {.name = "group-counts-covers", .run = GroupCountsAndCovers},
                                 {.name = "compilation-album", .run = CompilationAlbumArtist},
                                 {.name = "spotlight-order-limits", .run = SpotlightOrderingAndLimits}};
    return cases;
}

}  // namespace vw::tests
