#include "core/App.h"

#include "library/TagReader.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {

namespace {
vw::Controller*& CurrentController() {
    static vw::Controller* controller = nullptr;
    return controller;
}
}  // namespace
vw::Controller& Ctl() {
    return *CurrentController();
}
bool HasCtl() {
    return CurrentController() != nullptr;
}
const wchar_t* SortGlyph(const wchar_t* label) {
    std::wstring const l = label;
    if (l == L"Title" || l == L"Name") return L"\xE8D2";
    if (l == L"Artist") return L"\xE77B";
    if (l == L"Album") return L"\xE958";
    if (l == L"Length") return L"\xE916";
    if (l == L"Year" || l == L"Date added") return L"\xE787";
    return L"\xE8CB";
}
void SetController(vw::Controller* c) {
    CurrentController() = c;
}

std::wstring Wide(const std::string& s) {
    return vw::Widen(s);
}
bool IsCurrent(vw::TrackId id) {
    return Ctl().hasCur && Ctl().cur.id == id;
}

char JumpLetter(const std::string& s) {
    for (unsigned char const c : s) {
        if (std::isalpha(c) != 0) return static_cast<char>(std::toupper(c));
        if (c >= 0x80) return '#';
        if (std::isdigit(c) != 0) return '#';
    }
    return '#';
}

const wchar_t* TrackSortName(TrackSort s) {
    switch (s) {
    case TrackSort::Title:
        return L"Title";
    case TrackSort::Artist:
        return L"Artist";
    case TrackSort::Album:
        return L"Album";
    case TrackSort::DateAdded:
        return L"Date added";
    case TrackSort::Duration:
        return L"Length";
    case TrackSort::Year:
        return L"Year";
    }
    return L"";
}

std::vector<int> AllTrackIndices() {
    std::vector<int> v;
    if (!Ctl().snap) return v;
    v.resize(Ctl().snap->tracks.size());
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = static_cast<int>(i);
    return v;
}

std::vector<int> SortedTracks(const std::vector<int>& source, TrackSort sort, bool asc) {
    std::vector<int> v = source;
    if (!Ctl().snap) return v;
    const auto& tr = Ctl().snap->tracks;
    auto tie = [&](const vw::Track& a, const vw::Track& b) {
        int const c = vw::CompareNoCase(a.title, b.title);
        if (c) return c;
        return vw::CompareNoCase(a.path, b.path);
    };
    std::ranges::stable_sort(v, [&](int ia, int ib) {
        const vw::Track& a = tr[static_cast<size_t>(ia)];
        const vw::Track& b = tr[static_cast<size_t>(ib)];
        int c = 0;
        switch (sort) {
        case TrackSort::Title:
            c = tie(a, b);
            break;
        case TrackSort::Artist:
            c = vw::CompareNoCase(a.primaryArtist, b.primaryArtist);
            if (!c) c = vw::CompareNoCase(a.album, b.album);
            if (!c) {
                if (a.discNo != b.discNo)
                    c = a.discNo < b.discNo ? -1 : 1;
                else if (a.trackNo != b.trackNo)
                    c = a.trackNo < b.trackNo ? -1 : 1;
            }
            if (!c) c = tie(a, b);
            break;
        case TrackSort::Album:
            c = vw::CompareNoCase(a.album, b.album);
            if (!c) {
                if (a.discNo != b.discNo)
                    c = a.discNo < b.discNo ? -1 : 1;
                else if (a.trackNo != b.trackNo)
                    c = a.trackNo < b.trackNo ? -1 : 1;
            }
            if (!c) c = tie(a, b);
            break;
        case TrackSort::DateAdded:
            if (a.dateAdded != b.dateAdded)
                c = a.dateAdded < b.dateAdded ? -1 : 1;
            else
                c = tie(a, b);
            break;
        case TrackSort::Duration:
            if (a.durationSec != b.durationSec)
                c = a.durationSec < b.durationSec ? -1 : 1;
            else
                c = tie(a, b);
            break;
        case TrackSort::Year:
            if (a.year != b.year)
                c = a.year < b.year ? -1 : 1;
            else
                c = tie(a, b);
            break;
        }
        return asc ? c < 0 : c > 0;
    });
    return v;
}

std::vector<int> OrderedAlbumTracks(const vw::AlbumInfo& a) {
    std::vector<int> v = a.tracks;
    const auto& tr = Ctl().snap->tracks;
    std::ranges::stable_sort(v, [&](int ia, int ib) {
        const vw::Track& x = tr[static_cast<size_t>(ia)];
        const vw::Track& y = tr[static_cast<size_t>(ib)];
        if (x.discNo != y.discNo) return x.discNo < y.discNo;
        if (x.trackNo != y.trackNo) {
            if (x.trackNo == 0) return false;
            if (y.trackNo == 0) return true;
            return x.trackNo < y.trackNo;
        }
        return vw::CompareNoCase(x.title, y.title) < 0;
    });
    return v;
}

// Tracks of one album share one picture, so the key is the album when there is one.
namespace {
std::string CoverKey(const vw::Track& t) {
    if (!t.cover.externalPath.empty()) return "F|" + t.cover.externalPath;
    if (t.album != "Unknown Album" && !t.albumKey.empty()) return "A|" + t.albumKey;
    return "T|" + t.path;
}

}  // namespace

void FillCover(ItemData& d, const vw::Track& t, int px) {
    if (!t.cover.valid()) {
        d.imageKey.clear();
        d.imageLoader = nullptr;
        return;
    }
    d.imageKey = CoverKey(t) + "|" + std::to_string(px);
    d.imageLoader = [track = t, px]() -> DecodedImage {
        if (!track.cover.externalPath.empty())
            return DecodeImageFile(vw::Widen(track.cover.externalPath).c_str(), static_cast<UINT>(px));
        std::vector<uint8_t> bytes = vw::ReadCoverBytes(track);
        if (bytes.empty()) return {};
        return DecodeImageMemory(bytes.data(), bytes.size(), static_cast<UINT>(px));
    };
}

}  // namespace cr
