#include "ui/GroupActions.h"

#include "core/App.h"
#include "ui/Controls.h"
#include "ui/Icons.h"

namespace cr {
namespace {
std::vector<int> GroupTracks(const Detail& group) {
    auto const snapshot = Ctl().snap;
    if (!snapshot) return {};
    switch (group.kind) {
    case Detail::Album:
        for (auto const& album : snapshot->albums)
            if (!album.tracks.empty() &&
                snapshot->tracks[static_cast<size_t>(album.tracks.front())].albumKey == group.key)
                return OrderedAlbumTracks(album);
        break;
    case Detail::Artist:
        for (auto const& artist : snapshot->artists)
            if (artist.name == group.key) return SortedTracks(artist.tracks, TrackSort::Album, true);
        break;
    case Detail::Genre:
        for (auto const& genre : snapshot->genres)
            if (genre.name == group.key) return SortedTracks(genre.tracks, TrackSort::Artist, true);
        break;
    case Detail::Spotlight:
    case Detail::Playlist:
        break;
    }
    return {};
}

void QueueGroup(const Detail& group, bool next) {
    auto const tracks = GroupTracks(group);
    if (tracks.empty()) {
        H()->showToast(L"This group is no longer in the library");
        return;
    }
    Ctl().queueTracks(Ctl().idsOf(tracks), next);
}
}  // namespace

void PlayGroup(const Detail& group, bool shuffle) {
    auto const tracks = GroupTracks(group);
    if (tracks.empty()) {
        H()->showToast(L"This group is no longer in the library");
        return;
    }
    if (shuffle)
        Ctl().shuffleIndices(tracks);
    else
        Ctl().playIndices(tracks, 0);
}

void ShowGroupMenu(const Detail& group, Point at) {
    ShowMenu({{.label = L"Play",
               .glyph = icon::Play,
               .shortcut = L"",
               .onClick = [group = group] { PlayGroup(group); },
               .systemIcon = true},
              {.label = L"Shuffle",
               .glyph = icon::Shuffle,
               .shortcut = L"",
               .onClick = [group = group] { PlayGroup(group, true); },
               .systemIcon = true},
              {.label = L"Play next",
               .glyph = icon::PlayNext,
               .shortcut = L"",
               .onClick = [group = group] { QueueGroup(group, true); },
               .systemIcon = true},
              {.label = L"Add to queue",
               .glyph = icon::Queue,
               .shortcut = L"",
               .onClick = [group = group] { QueueGroup(group, false); },
               .systemIcon = true},
              {.label = L"Open",
               .glyph = icon::ChevronRight,
               .shortcut = L"",
               .onClick = [group = group] { OpenDetail(group); },
               .systemIcon = true}},
             at);
}
}  // namespace cr
