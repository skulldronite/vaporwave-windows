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

struct MpegHeader {
    int version = 0, layer = 0, bitrate = 0, sampleRate = 0, channels = 2, spf = 0, frameSize = 0;
    bool crc = false;
};

bool ParseMpegHeader(uint32_t h, MpegHeader& m) {
    if ((h & 0xFFE00000u) != 0xFFE00000u) return false;
    const auto vbits = (h >> 19u) & 3u;
    const auto lbits = (h >> 17u) & 3u;
    const auto br = (h >> 12u) & 15u;
    const auto sr = (h >> 10u) & 3u;
    if (vbits == 1 || lbits == 0 || br == 0 || br == 15 || sr == 3) return false;
    m.version = 25;
    if (vbits == 3)
        m.version = 1;
    else if (vbits == 2)
        m.version = 2;
    m.layer = static_cast<int>(4u - lbits);
    static const int br1[3][15] = {{0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448},
                                   {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},
                                   {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}};
    static const int br2[3][15] = {{0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256},
                                   {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},
                                   {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}};
    m.bitrate = (m.version == 1 ? br1 : br2)[m.layer - 1][br];
    static const int sr1[3] = {44100, 48000, 32000};
    int const base = sr1[sr];
    m.sampleRate = base;
    if (m.version == 2)
        m.sampleRate /= 2;
    else if (m.version == 25)
        m.sampleRate /= 4;
    bool const pad = ((h >> 9u) & 1u) != 0u;
    m.channels = (((h >> 6u) & 3u) == 3) ? 1 : 2;
    m.crc = ((h >> 16u) & 1u) == 0;
    if (m.layer == 1) {
        m.spf = 384;
        m.frameSize = (12 * m.bitrate * 1000 / m.sampleRate + (pad ? 1 : 0)) * 4;
    } else if (m.layer == 2) {
        m.spf = 1152;
        m.frameSize = 144 * m.bitrate * 1000 / m.sampleRate + (pad ? 1 : 0);
    } else {
        m.spf = m.version == 1 ? 1152 : 576;
        m.frameSize = (m.version == 1 ? 144 : 72) * m.bitrate * 1000 / m.sampleRate + (pad ? 1 : 0);
    }
    return m.frameSize > 4;
}

void ReadMpegAudioInfo(const FileReader& r, uint64_t audioStart, uint64_t audioEnd, Track& t) {
    std::vector<uint8_t> buf = r.bytes(audioStart, size_t{64} * 1024);
    // Skip leading zero padding then look for two consecutive valid frame headers.
    for (size_t i = 0; i + 4 < buf.size(); ++i) {
        if (buf[i] != 0xFFu) continue;
        MpegHeader m;
        if (!ParseMpegHeader(be32(&buf[i]), m)) continue;
        size_t const next = i + static_cast<size_t>(m.frameSize);
        if (next + 4 <= buf.size()) {
            MpegHeader m2;
            if (!ParseMpegHeader(be32(&buf[next]), m2) || m2.sampleRate != m.sampleRate || m2.layer != m.layer)
                continue;
        }
        t.sampleRate = m.sampleRate;
        t.channels = m.channels;
        t.bitDepth = 16;
        uint64_t const frameStart = audioStart + i;
        uint64_t audioBytes = audioEnd > frameStart ? audioEnd - frameStart : 0;

        // Xing / Info / VBRI header gives an exact frame count.
        int side = m.channels == 1 ? 9 : 17;
        if (m.version == 1) side = m.channels == 1 ? 17 : 32;
        size_t const xo = i + 4 + static_cast<size_t>(side) + (m.crc ? 2 : 0);
        double frames = 0;
        if (xo + 12 <= buf.size() && (std::memcmp(&buf[xo], "Xing", 4) == 0 || std::memcmp(&buf[xo], "Info", 4) == 0)) {
            uint32_t const fl = be32(&buf[xo + 4]);
            size_t q = xo + 8;
            if (((fl & 1u) != 0u) && q + 4 <= buf.size()) {
                frames = be32(&buf[q]);
                q += 4;
            }
            if (((fl & 2u) != 0u) && q + 4 <= buf.size()) {
                uint32_t const b = be32(&buf[q]);
                if (b > 0 && b < audioBytes) audioBytes = b;
            }
        } else if (i + 36 + 18 <= buf.size() && std::memcmp(&buf[i + 36], "VBRI", 4) == 0) {
            uint32_t const b = be32(&buf[i + 36 + 10]);
            frames = be32(&buf[i + 36 + 14]);
            if (b > 0 && b < audioBytes) audioBytes = b;
        }
        if (frames > 0) {
            t.durationSec = frames * m.spf / m.sampleRate;
            if (t.durationSec > 0) t.bitrateKbps = BitrateKbps(audioBytes, t.durationSec);
        } else {
            t.bitrateKbps = m.bitrate;
            t.durationSec = static_cast<double>(audioBytes) * 8.0 / (m.bitrate * 1000.0);
        }
        return;
    }
}

}  // namespace

void ReadMp3(const FileReader& r, Track& t) {
    Id3Tag tag = ParseId3Header(r);
    uint64_t const audioStart = tag.ok ? tag.end : 0;
    uint64_t audioEnd = r.size;
    bool coverFound = false;
    int coverType = -1;

    if (tag.ok) {
        std::string year;
        ForEachId3Frame(r, tag, [&](const Id3FrameInfo& f) {
            const std::string& id = f.id;
            auto const textOf = [&](size_t cap = 4096) {
                std::vector<uint8_t> d = r.bytes(f.dataOff, std::min<size_t>(f.size, cap));
                if (f.unsync) d = Deunsync(d);
                return DecodeId3Strings(d.data(), d.size());
            };
            if (id == "TIT2")
                t.title = Trim(JoinNonEmpty(textOf(), " / "));
            else if (id == "TPE1")
                t.artist = JoinNonEmpty(textOf(), ", ");
            else if (id == "TALB")
                t.album = Trim(JoinNonEmpty(textOf(), " "));
            else if (id == "TPE2")
                t.albumArtist = JoinNonEmpty(textOf(), ", ");
            else if (id == "TCON") {
                std::vector<std::string> parts;
                for (auto const& v : textOf())
                    parts.push_back(ResolveId3Genre(v));
                t.genreRaw = JoinNonEmpty(parts, ";");
            } else if (id == "TYER" || id == "TDRC" || id == "TORY" || id == "TDRL") {
                auto v = textOf();
                if (!v.empty() && year.empty() && LeadingInt(v[0]) >= 1000) year = v[0];
            } else if (id == "TRCK") {
                auto v = textOf();
                if (!v.empty()) t.trackNo = LeadingInt(v[0]);
            } else if (id == "TPOS") {
                auto v = textOf();
                if (!v.empty()) t.discNo = LeadingInt(v[0]);
            } else if (id == "USLT") {
                if (f.size > 8) t.hasLyrics = true;
            } else if (id == "APIC" && !f.unsync && f.size > 16) {
                std::vector<uint8_t> d = r.bytes(f.dataOff, std::min<size_t>(f.size, 600));
                if (d.size() < 8) return true;
                uint8_t const enc = d[0];
                size_t p = 1;
                if (tag.ver == 2)
                    p += 3;  // 3 char image format
                else {
                    while (p < d.size() && d[p] != 0)
                        ++p;
                    ++p;
                }  // MIME + NUL
                if (p >= d.size()) return true;
                int const picType = d[p++];
                p = SkipId3String(d.data(), d.size(), p, enc);
                if (p >= f.size) return true;
                bool const better = !coverFound || (picType == 3 && coverType != 3);
                if (better) {
                    t.cover.offset = f.dataOff + p;
                    t.cover.size = f.size - static_cast<uint32_t>(p);
                    coverFound = true;
                    coverType = picType;
                }
            }
            return true;
        });
        t.year = LeadingInt(year);
    }

    // ID3v1 trailer: fallback for files with no v2 tag, and it is not part of the audio.
    if (r.size >= 128) {
        uint8_t v1[128];
        if (r.read(r.size - 128, v1, 128) && std::memcmp(v1, "TAG", 3) == 0) {
            audioEnd = r.size - 128;
            auto const field = [&](int off, int len) {
                std::string s(reinterpret_cast<const char*>(v1) + off, len);
                s = StripNuls(s);
                size_t const nul = s.find('\0');
                if (nul != std::string::npos) s.resize(nul);
                if (!IsValidUtf8(s.data(), s.size())) s = Latin1ToUtf8(s.data(), s.size());
                return Trim(s);
            };
            if (t.title.empty()) t.title = field(3, 30);
            if (t.artist.empty()) t.artist = field(33, 30);
            if (t.album.empty()) t.album = field(63, 30);
            if (t.year == 0) t.year = LeadingInt(field(93, 4));
            if (v1[125] == 0 && v1[126] != 0 && t.trackNo == 0) t.trackNo = v1[126];
            if (t.genreRaw.empty()) t.genreRaw = Id3v1GenreName(v1[127]);
        }
    }
    ReadMpegAudioInfo(r, audioStart, audioEnd, t);
}

}  // namespace vw::tags
