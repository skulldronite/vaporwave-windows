#include "core/App.h"

#include "library/TagReader.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {

static vw::Controller* g_ctl = nullptr;
vw::Controller& Ctl() {
    return *g_ctl;
}
bool HasCtl() {
    return g_ctl != nullptr;
}
const wchar_t* SortGlyph(const wchar_t* label) {
    std::wstring l = label;
    if (l == L"Title" || l == L"Name") return L"\xE8D2";
    if (l == L"Artist") return L"\xE77B";
    if (l == L"Album") return L"\xE958";
    if (l == L"Length") return L"\xE916";
    if (l == L"Year" || l == L"Date added") return L"\xE787";
    return L"\xE8CB";
}
void SetController(vw::Controller* c) {
    g_ctl = c;
}

std::wstring Wide(const std::string& s) {
    return vw::Widen(s);
}
bool IsCurrent(vw::TrackId id) {
    return Ctl().hasCur && Ctl().cur.id == id;
}

char JumpLetter(const std::string& s) {
    for (unsigned char c : s) {
        if (std::isalpha(c)) return (char)std::toupper(c);
        if (c >= 0x80) return '#';
        if (std::isdigit(c)) return '#';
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
        v[i] = (int)i;
    return v;
}

std::vector<int> SortedTracks(const std::vector<int>& source, TrackSort sort, bool asc) {
    std::vector<int> v = source;
    if (!Ctl().snap) return v;
    const auto& tr = Ctl().snap->tracks;
    auto tie = [&](const vw::Track& a, const vw::Track& b) {
        int c = vw::CompareNoCase(a.title, b.title);
        if (c) return c;
        return vw::CompareNoCase(a.path, b.path);
    };
    std::stable_sort(v.begin(), v.end(), [&](int ia, int ib) {
        const vw::Track& a = tr[(size_t)ia];
        const vw::Track& b = tr[(size_t)ib];
        int c = 0;
        switch (sort) {
        case TrackSort::Title:
            c = tie(a, b);
            break;
        case TrackSort::Artist:
            c = vw::CompareNoCase(a.primaryArtist, b.primaryArtist);
            if (!c) c = vw::CompareNoCase(a.album, b.album);
            if (!c)
                c = (a.discNo != b.discNo) ? (a.discNo < b.discNo ? -1 : 1)
                                           : (a.trackNo != b.trackNo ? (a.trackNo < b.trackNo ? -1 : 1) : 0);
            if (!c) c = tie(a, b);
            break;
        case TrackSort::Album:
            c = vw::CompareNoCase(a.album, b.album);
            if (!c)
                c = (a.discNo != b.discNo) ? (a.discNo < b.discNo ? -1 : 1)
                                           : (a.trackNo != b.trackNo ? (a.trackNo < b.trackNo ? -1 : 1) : 0);
            if (!c) c = tie(a, b);
            break;
        case TrackSort::DateAdded:
            c = a.dateAdded < b.dateAdded ? -1 : (a.dateAdded > b.dateAdded ? 1 : tie(a, b));
            break;
        case TrackSort::Duration:
            c = a.durationSec < b.durationSec ? -1 : (a.durationSec > b.durationSec ? 1 : tie(a, b));
            break;
        case TrackSort::Year:
            c = a.year < b.year ? -1 : (a.year > b.year ? 1 : tie(a, b));
            break;
        }
        return asc ? c < 0 : c > 0;
    });
    return v;
}

std::vector<int> OrderedAlbumTracks(const vw::AlbumInfo& a) {
    std::vector<int> v = a.tracks;
    const auto& tr = Ctl().snap->tracks;
    std::stable_sort(v.begin(), v.end(), [&](int ia, int ib) {
        const vw::Track& x = tr[(size_t)ia];
        const vw::Track& y = tr[(size_t)ib];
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
static std::string CoverKey(const vw::Track& t) {
    if (!t.cover.externalPath.empty()) return "F|" + t.cover.externalPath;
    if (t.album != "Unknown Album" && !t.albumKey.empty()) return "A|" + t.albumKey;
    return "T|" + t.path;
}

void FillCover(ItemData& d, const vw::Track& t, int px) {
    if (!t.cover.valid()) {
        d.imageKey.clear();
        d.imageLoader = nullptr;
        return;
    }
    d.imageKey = CoverKey(t) + "|" + std::to_string(px);
    d.imageLoader = [t, px]() -> DecodedImage {
        if (!t.cover.externalPath.empty()) return DecodeImageFile(vw::Widen(t.cover.externalPath).c_str(), (UINT)px);
        std::vector<uint8_t> bytes = vw::ReadCoverBytes(t);
        if (bytes.empty()) return {};
        return DecodeImageMemory(bytes.data(), bytes.size(), (UINT)px);
    };
}

}  // namespace cr
