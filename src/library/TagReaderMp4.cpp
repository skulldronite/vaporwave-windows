#include "library/Genres.h"
#include "library/TagReaderInternal.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <map>

namespace vw::tags {

namespace {

struct Mp4Box {
    std::string type;
    size_t start{};
    size_t end{};
};  // content range inside the buffer

void ListBoxes(const uint8_t* buf, size_t from, size_t to, std::vector<Mp4Box>& out) {
    size_t p = from;
    while (p + 8 <= to) {
        uint64_t size = be32(buf + p);
        size_t hdr = 8;
        if (size == 1) {
            if (p + 16 > to) break;
            size = (static_cast<uint64_t>(be32(buf + p + 8)) << 32u) | be32(buf + p + 12);
            hdr = 16;
        } else if (size == 0) {
            size = to - p;
        }
        if (size < hdr || size > to - p) break;
        Mp4Box b;
        b.type.assign(reinterpret_cast<const char*>(buf) + p + 4, 4);
        b.start = p + hdr;
        b.end = static_cast<size_t>(p + size);
        out.push_back(b);
        p += static_cast<size_t>(size);
    }
}

const Mp4Box* FindBox(const std::vector<Mp4Box>& v, const char* type) {
    for (const auto& b : v)
        if (b.type == type) return &b;
    return nullptr;
}

std::vector<Mp4Box> Children(const uint8_t* buf, const Mp4Box& parent, size_t skip = 0) {
    std::vector<Mp4Box> v;
    ListBoxes(buf, parent.start + skip, parent.end, v);
    return v;
}

}  // namespace

bool ReadMp4(const FileReader& r, Track& t, std::string* lyricsOut) {
    // Walk the top-level boxes by seeking, so a huge mdat is never read.
    uint64_t pos = 0;
    std::vector<uint8_t> moov;
    uint64_t moovFileOff = 0;
    bool ftyp = false;
    while (pos + 8 <= r.size) {
        uint8_t h[16];
        if (!r.read(pos, h, 8)) break;
        uint64_t size = be32(h);
        size_t hdr = 8;
        if (size == 1) {
            if (!r.read(pos + 8, h + 8, 8)) break;
            size = (static_cast<uint64_t>(be32(h + 8)) << 32u) | be32(h + 12);
            hdr = 16;
        } else if (size == 0)
            size = r.size - pos;
        if (size < hdr || size > r.size - pos) return false;
        std::string const type(reinterpret_cast<char*>(h) + 4, 4);
        if (type == "ftyp") ftyp = true;
        if (type == "moov") {
            if (size - hdr > 64ull * 1024 * 1024) return false;
            moov = r.bytes(pos + hdr, static_cast<size_t>(size - hdr));
            moovFileOff = pos + hdr;
            break;
        }
        pos += size;
    }
    if (!ftyp && moov.empty()) return false;
    if (moov.empty()) return false;

    const uint8_t* buf = moov.data();
    std::vector<Mp4Box> top;
    ListBoxes(buf, 0, moov.size(), top);

    // Duration from mvhd.
    if (const Mp4Box* mvhd = FindBox(top, "mvhd")) {
        const uint8_t* d = buf + mvhd->start;
        size_t const len = mvhd->end - mvhd->start;
        if (len >= 20) {
            if (d[0] == 1 && len >= 32) {
                uint32_t const ts = be32(d + 20);
                uint64_t const dur = (static_cast<uint64_t>(be32(d + 24)) << 32u) | be32(d + 28);
                if (ts != 0u) t.durationSec = static_cast<double>(dur) / ts;
            } else if (d[0] == 0) {
                const uint32_t ts = be32(d + 12), dur = be32(d + 16);
                if (ts != 0u) t.durationSec = static_cast<double>(dur) / ts;
            }
        }
    }
    // Sample rate / channels / bit depth from the first audio sample entry.
    std::function<void(const Mp4Box&, int)> findAudio;
    bool gotAudio = false;
    findAudio = [&](const Mp4Box& parent, int depth) {
        if (gotAudio || depth > 6) return;
        for (auto const& c : Children(buf, parent)) {
            if (c.type == "stsd") {
                size_t const p = c.start + 8;  // version/flags + entry count
                if (p + 8 <= c.end) {
                    uint32_t const esize = be32(buf + p);
                    std::string const etype(reinterpret_cast<const char*>(buf) + p + 4, 4);
                    if ((etype == "mp4a" || etype == "alac") && p + esize <= c.end && esize >= 36) {
                        const uint8_t* e = buf + p + 8;
                        t.channels = static_cast<int>(be16(e + 16));
                        t.bitDepth = static_cast<int>(be16(e + 18));
                        t.sampleRate = static_cast<int>(be32(e + 24) >> 16u);
                        gotAudio = true;
                        if (etype == "alac") t.format = "M4A";
                    }
                }
            } else if (c.type == "trak" || c.type == "mdia" || c.type == "minf" || c.type == "stbl") {
                findAudio(c, depth + 1);
            }
        }
    };
    if (const Mp4Box* trak = FindBox(top, "trak")) {
        for (auto const& b : top)
            if (b.type == "trak" && !gotAudio) findAudio(b, 0);
        (void)trak;
    }
    if (t.bitDepth == 16 || t.bitDepth == 0) t.bitDepth = 16;

    // Tags: moov/udta/meta/ilst
    const Mp4Box* ilst = nullptr;
    std::vector<Mp4Box> metaKids, udtaKids;
    const Mp4Box* udta = FindBox(top, "udta");
    const Mp4Box* meta = nullptr;
    if (udta != nullptr) {
        udtaKids = Children(buf, *udta);
        meta = FindBox(udtaKids, "meta");
    }
    if (meta == nullptr) meta = FindBox(top, "meta");
    if (meta != nullptr) {
        metaKids = Children(buf, *meta, 4);
        ilst = FindBox(metaKids, "ilst");
    }

    uint64_t coverBytes = 0;
    if (ilst != nullptr) {
        for (auto const& item : Children(buf, *ilst)) {
            std::vector<Mp4Box> const kids = Children(buf, item);
            const Mp4Box* data = FindBox(kids, "data");
            if (data == nullptr) continue;
            const uint8_t* d = buf + data->start;
            size_t const len = data->end - data->start;
            if (len < 8) continue;
            uint32_t const dtype = be32(d) & 0xFFFFFFu;
            const uint8_t* payload = d + 8;
            size_t plen = len - 8;
            auto const text = [&]() {
                std::string const s(reinterpret_cast<const char*>(payload), plen);
                return Trim(s);
            };
            const std::string& ty = item.type;
            auto const is = [&](const char* a) { return ty.size() == 4 && std::memcmp(ty.data(), a, 4) == 0; };
            if (is("\xA9nam"))
                t.title = text();
            else if (is("\xA9"
                        "ART"))
                t.artist = text();
            else if (is("\xA9"
                        "alb"))
                t.album = text();
            else if (is("aART"))
                t.albumArtist = text();
            else if (is("\xA9"
                        "gen"))
                t.genreRaw = text();
            else if (is("gnre") && plen >= 2) {
                int const g = static_cast<int>(be16(payload)) - 1;
                if (t.genreRaw.empty()) t.genreRaw = Id3v1GenreName(g);
            } else if (is("\xA9"
                          "day"))
                t.year = LeadingInt(text());
            else if (is("trkn") && plen >= 4)
                t.trackNo = static_cast<int>(be16(payload + 2));
            else if (is("disk") && plen >= 4)
                t.discNo = static_cast<int>(be16(payload + 2));
            else if (is("\xA9"
                        "lyr")) {
                t.hasLyrics = plen > 8;
                if (lyricsOut != nullptr) *lyricsOut = text();
            } else if (is("covr") && plen > 8 && (dtype == 13 || dtype == 14)) {
                t.cover.offset = moovFileOff + data->start + 8;
                t.cover.size = static_cast<uint32_t>(plen);
                coverBytes = plen;
            }
        }
    }
    if (t.durationSec > 0) {
        uint64_t const audioBytes = r.size > coverBytes ? r.size - coverBytes : r.size;
        t.bitrateKbps = BitrateKbps(audioBytes, t.durationSec);
    }
    return gotAudio && t.sampleRate > 0 && t.channels > 0;
}

}  // namespace vw::tags
