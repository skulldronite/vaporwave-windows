#include "library/TagReader.h"

#include "library/Genres.h"
#include "util/File.h"
#include "util/Text.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>

namespace vw {

namespace fs = std::filesystem;

namespace {

// ---------------------------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------------------------
struct FileReader {
    UniqueFile f;
    uint64_t size = 0;
    explicit FileReader(const fs::path& p) : f(OpenFile(p, L"rb").file) {
        if (!f) return;
        // A file whose length cannot be measured is treated as unreadable (size stays 0, so every read fails).
        if (_fseeki64(f.get(), 0, SEEK_END) != 0) return;
        const __int64 end = _ftelli64(f.get());
        if (end < 0 || _fseeki64(f.get(), 0, SEEK_SET) != 0) return;
        size = static_cast<uint64_t>(end);
    }
    bool ok() const { return f != nullptr; }
    bool read(uint64_t off, void* buf, size_t n) {
        if (!f || off > size || n > size - off) return false;
        if (_fseeki64(f.get(), static_cast<__int64>(off), SEEK_SET) != 0) return false;
        return n == 0 || fread(buf, 1, n, f.get()) == n;
    }
    std::vector<uint8_t> bytes(uint64_t off, size_t n) {
        if (off >= size) return {};
        n = (size_t)std::min<uint64_t>(n, size - off);
        std::vector<uint8_t> v(n);
        if (n && !read(off, v.data(), n)) v.clear();
        return v;
    }
};

inline uint32_t be32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
inline uint32_t be24(const uint8_t* p) {
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}
inline uint32_t be16(const uint8_t* p) {
    return ((uint32_t)p[0] << 8) | p[1];
}
inline uint32_t le32(const uint8_t* p) {
    return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
}
inline uint32_t le16(const uint8_t* p) {
    return ((uint32_t)p[1] << 8) | p[0];
}
inline uint32_t synchsafe(const uint8_t* p) {
    return ((p[0] & 0x7Fu) << 21) | ((p[1] & 0x7Fu) << 14) | ((p[2] & 0x7Fu) << 7) | (p[3] & 0x7Fu);
}

int LeadingInt(const std::string& s) {
    int v = 0;
    size_t i = 0;
    while (i < s.size() && (s[i] == ' '))
        ++i;
    bool any = false;
    for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) {
        v = v * 10 + (s[i] - '0');
        any = true;
        if (v > 100000) break;
    }
    return any ? v : 0;
}

std::string StripNuls(std::string s) {
    while (!s.empty() && s.back() == '\0')
        s.pop_back();
    return s;
}

std::string JoinNonEmpty(const std::vector<std::string>& v, const char* sep) {
    std::string out;
    for (auto& s : v) {
        std::string t = Trim(s);
        if (t.empty()) continue;
        if (!out.empty()) out += sep;
        out += t;
    }
    return out;
}

// ---------------------------------------------------------------------------------------------
// Vorbis comments (FLAC + Ogg)
// ---------------------------------------------------------------------------------------------
using Comments = std::vector<std::pair<std::string, std::string>>;

bool ParseVorbisComments(const uint8_t* d, size_t n, Comments& out) {
    size_t p = 0;
    if (n < 8) return false;
    uint32_t vendor = le32(d);
    p = 4 + (size_t)vendor;
    if (p + 4 > n) return false;
    uint32_t count = le32(d + p);
    p += 4;
    for (uint32_t i = 0; i < count; ++i) {
        if (p + 4 > n) break;
        uint32_t len = le32(d + p);
        p += 4;
        if (len > n - p) break;
        std::string c((const char*)d + p, len);
        p += len;
        size_t eq = c.find('=');
        if (eq == std::string::npos || eq == 0) continue;
        std::string key = c.substr(0, eq);
        for (auto& ch : key)
            if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        out.emplace_back(key, c.substr(eq + 1));
    }
    return true;
}

std::vector<std::string> CommentAll(const Comments& c, const char* key) {
    std::vector<std::string> v;
    for (auto& kv : c)
        if (kv.first == key) v.push_back(kv.second);
    return v;
}
std::string CommentFirst(const Comments& c, const char* key) {
    for (auto& kv : c)
        if (kv.first == key) return kv.second;
    return {};
}

void ApplyComments(const Comments& c, Track& t) {
    t.title = Trim(CommentFirst(c, "TITLE"));
    t.artist = JoinNonEmpty(CommentAll(c, "ARTIST"), ", ");
    t.album = Trim(CommentFirst(c, "ALBUM"));
    t.albumArtist = Trim(CommentFirst(c, "ALBUMARTIST"));
    if (t.albumArtist.empty()) t.albumArtist = Trim(CommentFirst(c, "ALBUM ARTIST"));
    t.genreRaw = JoinNonEmpty(CommentAll(c, "GENRE"), ";");
    std::string date = CommentFirst(c, "DATE");
    if (date.empty()) date = CommentFirst(c, "YEAR");
    t.year = LeadingInt(date);
    if (t.year > 0 && t.year < 1000) t.year = 0;
    t.trackNo = LeadingInt(CommentFirst(c, "TRACKNUMBER"));
    std::string disc = CommentFirst(c, "DISCNUMBER");
    if (disc.empty()) disc = CommentFirst(c, "DISC");
    t.discNo = LeadingInt(disc);
    t.hasLyrics = !Trim(CommentFirst(c, "LYRICS")).empty() || !Trim(CommentFirst(c, "UNSYNCEDLYRICS")).empty();
}

// ---------------------------------------------------------------------------------------------
// ID3v2
// ---------------------------------------------------------------------------------------------
struct Id3Tag {
    bool ok = false;
    int ver = 0;
    uint8_t flags = 0;
    uint64_t end = 0;  // first byte after the tag (including padding)
};

Id3Tag ParseId3Header(FileReader& r, uint64_t at = 0) {
    Id3Tag t;
    uint8_t h[10];
    if (!r.read(at, h, 10) || std::memcmp(h, "ID3", 3) != 0) return t;
    if (h[3] < 2 || h[3] > 4) return t;
    t.ver = h[3];
    t.flags = h[5];
    uint64_t size = synchsafe(h + 6);
    t.end = at + 10 + size + ((t.ver == 4 && (t.flags & 0x10)) ? 10 : 0);
    if (t.end > r.size) t.end = r.size;
    t.ok = true;
    return t;
}

std::vector<uint8_t> Deunsync(const std::vector<uint8_t>& in) {
    std::vector<uint8_t> out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        out.push_back(in[i]);
        if (in[i] == 0xFF && i + 1 < in.size() && in[i + 1] == 0x00) ++i;
    }
    return out;
}

struct Id3FrameInfo {
    std::string id;  // normalised to 4 chars when possible (v2.2 ids are mapped)
    uint64_t dataOff = 0;
    uint32_t size = 0;
    bool unsync = false;
};

std::string MapV22(const std::string& id) {
    static const std::map<std::string, std::string> m = {
        {"TT2", "TIT2"}, {"TP1", "TPE1"}, {"TAL", "TALB"}, {"TP2", "TPE2"}, {"TCO", "TCON"},
        {"TYE", "TYER"}, {"TRK", "TRCK"}, {"TPA", "TPOS"}, {"ULT", "USLT"}, {"PIC", "APIC"}};
    auto it = m.find(id);
    return it == m.end() ? id : it->second;
}

template <class F>
void ForEachId3Frame(FileReader& r, const Id3Tag& tag, F&& cb) {
    uint64_t pos = 10;
    if (tag.flags & 0x40) {  // extended header
        uint8_t e[4];
        if (!r.read(10, e, 4)) return;
        pos = 10 + (tag.ver == 4 ? synchsafe(e) : be32(e) + 4);
    }
    const uint32_t hdr = tag.ver == 2 ? 6 : 10;
    while (pos + hdr <= tag.end) {
        uint8_t h[10];
        if (!r.read(pos, h, hdr)) break;
        if (h[0] == 0) break;  // padding
        Id3FrameInfo f;
        uint32_t flags = 0;
        if (tag.ver == 2) {
            f.id = MapV22(std::string((char*)h, 3));
            f.size = be24(h + 3);
        } else {
            f.id.assign((char*)h, 4);
            f.size = tag.ver == 4 ? synchsafe(h + 4) : be32(h + 4);
            flags = be16(h + 8);
        }
        f.dataOff = pos + hdr;
        if (f.dataOff + f.size > tag.end) break;
        pos = f.dataOff + f.size;

        bool skip = false;
        if (tag.ver == 3) {
            if (flags & 0x00C0) skip = true;  // compressed / encrypted
            if (flags & 0x0020) {
                f.dataOff += 1;
                if (f.size) f.size -= 1;
            }  // grouping byte
        } else if (tag.ver == 4) {
            if (flags & 0x000C) skip = true;  // compressed / encrypted
            if (flags & 0x0040) {
                f.dataOff += 1;
                if (f.size) f.size -= 1;
            }  // grouping byte
            if (flags & 0x0001) {
                f.dataOff += 4;
                f.size = f.size > 4 ? f.size - 4 : 0;
            }  // data length indicator
            if (flags & 0x0002) f.unsync = true;
        }
        if (tag.ver == 3 && (tag.flags & 0x80)) f.unsync = true;
        if (skip) continue;
        if (!cb(f)) break;
    }
}

// Splits an ID3 text block (first byte = encoding) into its NUL-separated values.
std::vector<std::string> DecodeId3Strings(const uint8_t* d, size_t n, size_t start = 0) {
    std::vector<std::string> out;
    if (n <= start) return out;
    uint8_t enc = d[start];
    size_t p = start + 1;
    auto emit8 = [&](size_t a, size_t b, bool latin) {
        std::string s((const char*)d + a, b - a);
        if (latin && !IsValidUtf8(s.data(), s.size())) s = Latin1ToUtf8(s.data(), s.size());
        out.push_back(StripNuls(s));
    };
    if (enc == 0 || enc == 3) {
        size_t a = p;
        for (size_t i = p; i <= n; ++i) {
            if (i == n || d[i] == 0) {
                if (i > a || i < n) emit8(a, i, enc == 0);
                a = i + 1;
            }
        }
        if (!out.empty() && out.back().empty()) out.pop_back();
    } else {
        auto emit16 = [&](size_t a, size_t b) {
            size_t s = a;
            bool be = (enc == 2);
            if (b - s >= 2) {
                if (d[s] == 0xFF && d[s + 1] == 0xFE) {
                    be = false;
                    s += 2;
                } else if (d[s] == 0xFE && d[s + 1] == 0xFF) {
                    be = true;
                    s += 2;
                }
            }
            if (b > s) out.push_back(StripNuls(Utf16ToUtf8((const char*)d + s, (b - s) & ~(size_t)1, be)));
        };
        size_t a = p;
        for (size_t i = p; i + 1 < n; i += 2) {
            if (d[i] == 0 && d[i + 1] == 0) {
                emit16(a, i);
                a = i + 2;
            }
        }
        if (a + 1 < n) emit16(a, n);
    }
    return out;
}

// Skips an encoded, terminated string starting at `p`; returns the offset after the terminator.
size_t SkipId3String(const uint8_t* d, size_t n, size_t p, uint8_t enc) {
    if (enc == 1 || enc == 2) {
        for (size_t i = p; i + 1 < n; i += 2)
            if (d[i] == 0 && d[i + 1] == 0) return i + 2;
        return n;
    }
    for (size_t i = p; i < n; ++i)
        if (d[i] == 0) return i + 1;
    return n;
}

struct MpegHeader {
    int version = 0, layer = 0, bitrate = 0, sampleRate = 0, channels = 2, spf = 0, frameSize = 0;
    bool crc = false;
};

bool ParseMpegHeader(uint32_t h, MpegHeader& m) {
    if ((h & 0xFFE00000u) != 0xFFE00000u) return false;
    int vbits = (h >> 19) & 3, lbits = (h >> 17) & 3, br = (h >> 12) & 15, sr = (h >> 10) & 3;
    if (vbits == 1 || lbits == 0 || br == 0 || br == 15 || sr == 3) return false;
    m.version = vbits == 3 ? 1 : (vbits == 2 ? 2 : 25);
    m.layer = 4 - lbits;
    static const int br1[3][15] = {{0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448},
                                   {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},
                                   {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}};
    static const int br2[3][15] = {{0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256},
                                   {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},
                                   {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}};
    m.bitrate = (m.version == 1 ? br1 : br2)[m.layer - 1][br];
    static const int sr1[3] = {44100, 48000, 32000};
    int base = sr1[sr];
    m.sampleRate = m.version == 1 ? base : (m.version == 2 ? base / 2 : base / 4);
    bool pad = (h >> 9) & 1;
    m.channels = (((h >> 6) & 3) == 3) ? 1 : 2;
    m.crc = ((h >> 16) & 1) == 0;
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

void ReadMpegAudioInfo(FileReader& r, uint64_t audioStart, uint64_t audioEnd, Track& t) {
    std::vector<uint8_t> buf = r.bytes(audioStart, 64 * 1024);
    // Skip leading zero padding then look for two consecutive valid frame headers.
    for (size_t i = 0; i + 4 < buf.size(); ++i) {
        if (buf[i] != 0xFF) continue;
        MpegHeader m;
        if (!ParseMpegHeader(be32(&buf[i]), m)) continue;
        size_t next = i + (size_t)m.frameSize;
        if (next + 4 <= buf.size()) {
            MpegHeader m2;
            if (!ParseMpegHeader(be32(&buf[next]), m2) || m2.sampleRate != m.sampleRate || m2.layer != m.layer)
                continue;
        }
        t.sampleRate = m.sampleRate;
        t.channels = m.channels;
        t.bitDepth = 16;
        uint64_t frameStart = audioStart + i;
        uint64_t audioBytes = audioEnd > frameStart ? audioEnd - frameStart : 0;

        // Xing / Info / VBRI header gives an exact frame count.
        int side = m.version == 1 ? (m.channels == 1 ? 17 : 32) : (m.channels == 1 ? 9 : 17);
        size_t xo = i + 4 + (size_t)side + (m.crc ? 2 : 0);
        double frames = 0;
        if (xo + 12 <= buf.size() && (std::memcmp(&buf[xo], "Xing", 4) == 0 || std::memcmp(&buf[xo], "Info", 4) == 0)) {
            uint32_t fl = be32(&buf[xo + 4]);
            size_t q = xo + 8;
            if ((fl & 1) && q + 4 <= buf.size()) {
                frames = be32(&buf[q]);
                q += 4;
            }
            if ((fl & 2) && q + 4 <= buf.size()) {
                uint32_t b = be32(&buf[q]);
                if (b > 0 && b < audioBytes) audioBytes = b;
            }
        } else if (i + 36 + 18 <= buf.size() && std::memcmp(&buf[i + 36], "VBRI", 4) == 0) {
            uint32_t b = be32(&buf[i + 36 + 10]);
            frames = be32(&buf[i + 36 + 14]);
            if (b > 0 && b < audioBytes) audioBytes = b;
        }
        if (frames > 0) {
            t.durationSec = frames * m.spf / m.sampleRate;
            if (t.durationSec > 0) t.bitrateKbps = (int)(audioBytes * 8.0 / t.durationSec / 1000.0 + 0.5);
        } else {
            t.bitrateKbps = m.bitrate;
            t.durationSec = audioBytes * 8.0 / (m.bitrate * 1000.0);
        }
        return;
    }
}

void ReadMp3(FileReader& r, Track& t) {
    Id3Tag tag = ParseId3Header(r);
    uint64_t audioStart = tag.ok ? tag.end : 0;
    uint64_t audioEnd = r.size;
    bool coverFound = false;
    int coverType = -1;

    if (tag.ok) {
        std::string year;
        ForEachId3Frame(r, tag, [&](const Id3FrameInfo& f) {
            const std::string& id = f.id;
            auto textOf = [&](size_t cap = 4096) {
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
                for (auto& v : textOf())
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
                uint8_t enc = d[0];
                size_t p = 1;
                if (tag.ver == 2)
                    p += 3;  // 3 char image format
                else {
                    while (p < d.size() && d[p] != 0)
                        ++p;
                    ++p;
                }  // MIME + NUL
                if (p >= d.size()) return true;
                int picType = d[p++];
                p = SkipId3String(d.data(), d.size(), p, enc);
                if (p >= f.size) return true;
                bool better = !coverFound || (picType == 3 && coverType != 3);
                if (better) {
                    t.cover.offset = f.dataOff + p;
                    t.cover.size = f.size - (uint32_t)p;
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
            auto field = [&](int off, int len) {
                std::string s((const char*)v1 + off, len);
                s = StripNuls(s);
                size_t nul = s.find('\0');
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

std::string ReadId3Lyrics(FileReader& r) {
    Id3Tag tag = ParseId3Header(r);
    if (!tag.ok) return {};
    std::string result;
    ForEachId3Frame(r, tag, [&](const Id3FrameInfo& f) {
        if (f.id != "USLT" || f.size < 5) return true;
        std::vector<uint8_t> d = r.bytes(f.dataOff, std::min<size_t>(f.size, 1 << 20));
        if (f.unsync) d = Deunsync(d);
        if (d.size() < 5) return true;
        uint8_t enc = d[0];
        size_t p = SkipId3String(d.data(), d.size(), 4, enc);
        if (p >= d.size()) return true;
        // Re-pack as "encoding byte + text" so the shared decoder can handle it.
        std::vector<uint8_t> text;
        text.push_back(enc);
        text.insert(text.end(), d.begin() + (long)p, d.end());
        auto v = DecodeId3Strings(text.data(), text.size());
        // A lyrics body may legitimately contain NULs only at the end, so everything is one value.
        std::string joined;
        for (size_t i = 0; i < v.size(); ++i) {
            if (i) joined += "\n";
            joined += v[i];
        }
        joined = Trim(joined);
        if (!joined.empty()) {
            result = joined;
            return false;
        }
        return true;
    });
    return result;
}

// ---------------------------------------------------------------------------------------------
// FLAC
// ---------------------------------------------------------------------------------------------
bool ReadFlac(FileReader& r, Track& t, std::string* lyricsOut = nullptr) {
    uint64_t pos = 0;
    Id3Tag id3 = ParseId3Header(r);
    if (id3.ok) pos = id3.end;
    uint8_t magic[4];
    if (!r.read(pos, magic, 4) || std::memcmp(magic, "fLaC", 4) != 0) return false;
    pos += 4;
    bool coverFound = false;
    int coverType = -1;
    for (;;) {
        uint8_t h[4];
        if (!r.read(pos, h, 4)) break;
        bool last = (h[0] & 0x80) != 0;
        int type = h[0] & 0x7F;
        uint32_t len = be24(h + 1);
        uint64_t dataOff = pos + 4;
        if (dataOff + len > r.size) break;
        if (type == 0 && len >= 18) {
            uint8_t s[18];
            if (r.read(dataOff, s, 18)) {
                const uint8_t* b = s + 10;
                t.sampleRate = (int)((b[0] << 12) | (b[1] << 4) | (b[2] >> 4));
                t.channels = ((b[2] >> 1) & 7) + 1;
                t.bitDepth = (int)((((b[2] & 1) << 4) | (b[3] >> 4)) + 1);
                uint64_t total = ((uint64_t)(b[3] & 0xF) << 32) | ((uint64_t)b[4] << 24) | ((uint64_t)b[5] << 16) |
                                 ((uint64_t)b[6] << 8) | b[7];
                if (t.sampleRate > 0 && total > 0) t.durationSec = (double)total / t.sampleRate;
            }
        } else if (type == 4 && len > 8 && len < 8u * 1024 * 1024) {
            std::vector<uint8_t> d = r.bytes(dataOff, len);
            Comments c;
            if (ParseVorbisComments(d.data(), d.size(), c)) {
                ApplyComments(c, t);
                if (lyricsOut) {
                    std::string ly = CommentFirst(c, "LYRICS");
                    if (Trim(ly).empty()) ly = CommentFirst(c, "UNSYNCEDLYRICS");
                    *lyricsOut = Trim(ly);
                }
            }
        } else if (type == 6 && len > 32) {
            std::vector<uint8_t> d = r.bytes(dataOff, std::min<uint32_t>(len, 4096));
            if (d.size() > 32) {
                uint32_t picType = be32(d.data());
                uint32_t mimeLen = be32(d.data() + 4);
                size_t p = 8 + (size_t)mimeLen;
                if (p + 4 <= d.size()) {
                    uint32_t descLen = be32(d.data() + p);
                    p += 4 + (size_t)descLen + 16;
                    if (p + 4 <= d.size()) {
                        uint32_t dataLen = be32(d.data() + p);
                        p += 4;
                        if (p + dataLen <= len && dataLen > 0) {
                            bool better = !coverFound || (picType == 3 && coverType != 3);
                            if (better) {
                                t.cover.offset = dataOff + p;
                                t.cover.size = dataLen;
                                coverFound = true;
                                coverType = (int)picType;
                            }
                        }
                    }
                }
            }
        }
        pos = dataOff + len;
        if (last) break;
    }
    if (t.durationSec > 0) t.bitrateKbps = (int)(r.size * 8.0 / t.durationSec / 1000.0 + 0.5);
    return t.sampleRate > 0;
}

// ---------------------------------------------------------------------------------------------
// WAV
// ---------------------------------------------------------------------------------------------
bool ReadWav(FileReader& r, Track& t) {
    uint8_t h[12];
    if (!r.read(0, h, 12) || std::memcmp(h, "RIFF", 4) != 0 || std::memcmp(h + 8, "WAVE", 4) != 0) return false;
    uint64_t pos = 12;
    uint32_t byteRate = 0;
    uint64_t dataSize = 0;
    bool haveFmt = false;
    while (pos + 8 <= r.size) {
        uint8_t ch[8];
        if (!r.read(pos, ch, 8)) break;
        uint64_t sz = le32(ch + 4);
        uint64_t body = pos + 8;
        if (std::memcmp(ch, "fmt ", 4) == 0 && sz >= 16) {
            uint8_t f[16];
            if (r.read(body, f, 16)) {
                t.channels = (int)le16(f + 2);
                t.sampleRate = (int)le32(f + 4);
                byteRate = le32(f + 8);
                t.bitDepth = (int)le16(f + 14);
                haveFmt = true;
            }
        } else if (std::memcmp(ch, "data", 4) == 0) {
            if (sz == 0xFFFFFFFFull || body + sz > r.size) sz = r.size - body;
            dataSize = sz;
        } else if (std::memcmp(ch, "LIST", 4) == 0 && sz >= 4) {
            uint8_t lt[4];
            if (r.read(body, lt, 4) && std::memcmp(lt, "INFO", 4) == 0) {
                std::vector<uint8_t> d = r.bytes(body + 4, (size_t)std::min<uint64_t>(sz - 4, 1 << 16));
                size_t p = 0;
                while (p + 8 <= d.size()) {
                    uint32_t l = le32(&d[p + 4]);
                    if (p + 8 + l > d.size()) break;
                    std::string val((const char*)&d[p + 8], l);
                    val = Trim(StripNuls(val));
                    if (!IsValidUtf8(val.data(), val.size())) val = Latin1ToUtf8(val.data(), val.size());
                    if (std::memcmp(&d[p], "INAM", 4) == 0)
                        t.title = val;
                    else if (std::memcmp(&d[p], "IART", 4) == 0)
                        t.artist = val;
                    else if (std::memcmp(&d[p], "IPRD", 4) == 0)
                        t.album = val;
                    else if (std::memcmp(&d[p], "IGNR", 4) == 0)
                        t.genreRaw = val;
                    else if (std::memcmp(&d[p], "ICRD", 4) == 0)
                        t.year = LeadingInt(val);
                    else if (std::memcmp(&d[p], "ITRK", 4) == 0)
                        t.trackNo = LeadingInt(val);
                    p += 8 + l + (l & 1);
                }
            }
        }
        pos = body + sz + (sz & 1);
    }
    if (!haveFmt) return false;
    if (byteRate > 0 && dataSize > 0) {
        t.durationSec = (double)dataSize / byteRate;
        t.bitrateKbps = (int)(byteRate * 8 / 1000);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// MP4 / M4A
// ---------------------------------------------------------------------------------------------
struct Mp4Box {
    std::string type;
    size_t start;
    size_t end;
};  // content range inside the buffer

void ListBoxes(const uint8_t* buf, size_t from, size_t to, std::vector<Mp4Box>& out) {
    size_t p = from;
    while (p + 8 <= to) {
        uint64_t size = be32(buf + p);
        size_t hdr = 8;
        if (size == 1) {
            if (p + 16 > to) break;
            size = ((uint64_t)be32(buf + p + 8) << 32) | be32(buf + p + 12);
            hdr = 16;
        } else if (size == 0) {
            size = to - p;
        }
        if (size < hdr || p + size > to) break;
        Mp4Box b;
        b.type.assign((const char*)buf + p + 4, 4);
        b.start = p + hdr;
        b.end = (size_t)(p + size);
        out.push_back(b);
        p += (size_t)size;
    }
}

const Mp4Box* FindBox(const std::vector<Mp4Box>& v, const char* type) {
    for (auto& b : v)
        if (b.type == type) return &b;
    return nullptr;
}

std::vector<Mp4Box> Children(const uint8_t* buf, const Mp4Box& parent, size_t skip = 0) {
    std::vector<Mp4Box> v;
    ListBoxes(buf, parent.start + skip, parent.end, v);
    return v;
}

bool ReadMp4(FileReader& r, Track& t, std::string* lyricsOut = nullptr) {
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
            size = ((uint64_t)be32(h + 8) << 32) | be32(h + 12);
            hdr = 16;
        } else if (size == 0)
            size = r.size - pos;
        if (size < hdr) break;
        std::string type((char*)h + 4, 4);
        if (type == "ftyp") ftyp = true;
        if (type == "moov") {
            if (size - hdr > 64ull * 1024 * 1024) return false;
            moov = r.bytes(pos + hdr, (size_t)(size - hdr));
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
        size_t len = mvhd->end - mvhd->start;
        if (len >= 20) {
            if (d[0] == 1 && len >= 32) {
                uint32_t ts = be32(d + 20);
                uint64_t dur = ((uint64_t)be32(d + 24) << 32) | be32(d + 28);
                if (ts) t.durationSec = (double)dur / ts;
            } else {
                uint32_t ts = be32(d + 12), dur = be32(d + 16);
                if (ts) t.durationSec = (double)dur / ts;
            }
        }
    }
    // Sample rate / channels / bit depth from the first audio sample entry.
    std::function<void(const Mp4Box&, int)> findAudio;
    bool gotAudio = false;
    findAudio = [&](const Mp4Box& parent, int depth) {
        if (gotAudio || depth > 6) return;
        for (auto& c : Children(buf, parent)) {
            if (c.type == "stsd") {
                size_t p = c.start + 8;  // version/flags + entry count
                if (p + 8 <= c.end) {
                    uint32_t esize = be32(buf + p);
                    std::string etype((const char*)buf + p + 4, 4);
                    if ((etype == "mp4a" || etype == "alac") && p + esize <= c.end && esize >= 36) {
                        const uint8_t* e = buf + p + 8;
                        t.channels = (int)be16(e + 16);
                        t.bitDepth = (int)be16(e + 18);
                        t.sampleRate = (int)(be32(e + 24) >> 16);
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
        for (auto& b : top)
            if (b.type == "trak" && !gotAudio) findAudio(b, 0);
        (void)trak;
    }
    if (t.bitDepth == 16 || t.bitDepth == 0) t.bitDepth = 16;

    // Tags: moov/udta/meta/ilst
    const Mp4Box* ilst = nullptr;
    std::vector<Mp4Box> metaKids, udtaKids;
    const Mp4Box* udta = FindBox(top, "udta");
    const Mp4Box* meta = nullptr;
    if (udta) {
        udtaKids = Children(buf, *udta);
        meta = FindBox(udtaKids, "meta");
    }
    if (!meta) meta = FindBox(top, "meta");
    if (meta) {
        metaKids = Children(buf, *meta, 4);
        ilst = FindBox(metaKids, "ilst");
    }

    uint64_t coverBytes = 0;
    if (ilst) {
        for (auto& item : Children(buf, *ilst)) {
            std::vector<Mp4Box> kids = Children(buf, item);
            const Mp4Box* data = FindBox(kids, "data");
            if (!data) continue;
            const uint8_t* d = buf + data->start;
            size_t len = data->end - data->start;
            if (len < 8) continue;
            uint32_t dtype = be32(d) & 0xFFFFFF;
            const uint8_t* payload = d + 8;
            size_t plen = len - 8;
            auto text = [&]() {
                std::string s((const char*)payload, plen);
                return Trim(s);
            };
            const std::string& ty = item.type;
            auto is = [&](const char* a) { return ty.size() == 4 && std::memcmp(ty.data(), a, 4) == 0; };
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
                int g = (int)be16(payload) - 1;
                if (t.genreRaw.empty()) t.genreRaw = Id3v1GenreName(g);
            } else if (is("\xA9"
                          "day"))
                t.year = LeadingInt(text());
            else if (is("trkn") && plen >= 4)
                t.trackNo = (int)be16(payload + 2);
            else if (is("disk") && plen >= 4)
                t.discNo = (int)be16(payload + 2);
            else if (is("\xA9"
                        "lyr")) {
                t.hasLyrics = plen > 8;
                if (lyricsOut) *lyricsOut = text();
            } else if (is("covr") && plen > 8 && (dtype == 13 || dtype == 14)) {
                t.cover.offset = moovFileOff + data->start + 8;
                t.cover.size = (uint32_t)plen;
                coverBytes = plen;
            }
        }
    }
    if (t.durationSec > 0) {
        uint64_t audioBytes = r.size > coverBytes ? r.size - coverBytes : r.size;
        t.bitrateKbps = (int)(audioBytes * 8.0 / t.durationSec / 1000.0 + 0.5);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Ogg Vorbis
// ---------------------------------------------------------------------------------------------
bool ReadOgg(FileReader& r, Track& t, std::string* lyricsOut = nullptr) {
    uint64_t pos = 0;
    std::vector<uint8_t> packet;
    std::vector<std::vector<uint8_t>> packets;
    while (packets.size() < 2 && pos + 27 <= r.size && pos < 16u * 1024 * 1024) {
        uint8_t h[27];
        if (!r.read(pos, h, 27) || std::memcmp(h, "OggS", 4) != 0) break;
        int nseg = h[26];
        uint8_t segs[255];
        if (!r.read(pos + 27, segs, nseg)) break;
        uint64_t body = pos + 27 + nseg;
        for (int i = 0; i < nseg; ++i) {
            std::vector<uint8_t> seg = r.bytes(body, segs[i]);
            body += segs[i];
            packet.insert(packet.end(), seg.begin(), seg.end());
            if (segs[i] < 255) {
                packets.push_back(std::move(packet));
                packet.clear();
                if (packets.size() >= 2) break;
            }
        }
        pos = body;
    }
    if (packets.size() < 2) return false;
    const auto& id = packets[0];
    if (id.size() >= 8 && std::memcmp(id.data(), "OpusHead", 8) == 0) return false;  // Opus: not playable yet
    if (id.size() < 30 || id[0] != 1 || std::memcmp(&id[1], "vorbis", 6) != 0) return false;
    t.channels = id[11];
    t.sampleRate = (int)le32(&id[12]);
    t.bitDepth = 16;
    const auto& cm = packets[1];
    if (cm.size() > 7 && cm[0] == 3 && std::memcmp(&cm[1], "vorbis", 6) == 0) {
        Comments c;
        if (ParseVorbisComments(cm.data() + 7, cm.size() - 7, c)) {
            ApplyComments(c, t);
            if (lyricsOut) {
                *lyricsOut = Trim(CommentFirst(c, "LYRICS"));
                if (lyricsOut->empty()) *lyricsOut = Trim(CommentFirst(c, "UNSYNCEDLYRICS"));
            }
        }
    }
    // Duration: granule position of the last page.
    size_t tail = (size_t)std::min<uint64_t>(r.size, 64 * 1024);
    std::vector<uint8_t> d = r.bytes(r.size - tail, tail);
    for (size_t i = d.size(); i >= 14; --i) {
        size_t k = i - 14;
        if (std::memcmp(&d[k], "OggS", 4) == 0) {
            uint64_t gp = ((uint64_t)le32(&d[k + 10]) << 32) | le32(&d[k + 6]);
            if (gp != ~0ull && t.sampleRate > 0) t.durationSec = (double)gp / t.sampleRate;
            break;
        }
        if (k == 0) break;
    }
    if (t.durationSec > 0) t.bitrateKbps = (int)(r.size * 8.0 / t.durationSec / 1000.0 + 0.5);
    return t.sampleRate > 0;
}

std::wstring LowerExt(const fs::path& p) {
    std::wstring e = p.extension().wstring();
    for (auto& c : e)
        c = (wchar_t)towlower(c);
    return e;
}

}  // namespace

// -------------------------------------------------------------------------------------------------
bool IsScannableExtension(const std::wstring& e) {
    return e == L".mp3" || e == L".flac" || e == L".wav" || e == L".m4a" || e == L".ogg";
}

bool IsPlayableExtension(const std::wstring& e) {
    return IsScannableExtension(e) || e == L".aac" || e == L".mp4" || e == L".wma" || e == L".oga";
}

bool ReadTrackInfo(const fs::path& file, Track& t) {
    FileReader r(file);
    if (!r.ok()) return false;
    std::wstring ext = LowerExt(file);
    t.path = PathToUtf8(file);
    t.sizeBytes = r.size;

    bool ok = false;
    if (ext == L".mp3") {
        t.format = "MP3";
        ReadMp3(r, t);
        ok = true;
    } else if (ext == L".flac") {
        t.format = "FLAC";
        ok = ReadFlac(r, t);
    } else if (ext == L".wav") {
        t.format = "WAV";
        ok = ReadWav(r, t);
    } else if (ext == L".m4a" || ext == L".mp4") {
        t.format = "M4A";
        ok = ReadMp4(r, t);
    } else if (ext == L".ogg" || ext == L".oga") {
        t.format = "OGG";
        ok = ReadOgg(r, t);
    } else if (ext == L".aac") {
        t.format = "AAC";
        ok = true;
    } else if (ext == L".wma") {
        t.format = "WMA";
        ok = true;
    } else
        ok = false;
    if (!ok) return false;

    if (t.title.empty()) t.title = PathToUtf8(file.stem());
    if (!t.cover.valid()) t.cover.externalPath = FindFolderCover(file);

    std::error_code ec;
    auto ft = fs::last_write_time(file, ec);
    if (!ec) t.mtime = (int64_t)ft.time_since_epoch().count();
    t.genres.clear();
    FinalizeTrack(t);
    return true;
}

std::string ReadEmbeddedLyrics(const fs::path& file) {
    FileReader r(file);
    if (!r.ok()) return {};
    std::wstring ext = LowerExt(file);
    Track scratch;
    std::string lyrics;
    if (ext == L".mp3") return ReadId3Lyrics(r);
    if (ext == L".flac") {
        ReadFlac(r, scratch, &lyrics);
        return lyrics;
    }
    if (ext == L".m4a" || ext == L".mp4") {
        ReadMp4(r, scratch, &lyrics);
        return lyrics;
    }
    if (ext == L".ogg" || ext == L".oga") {
        ReadOgg(r, scratch, &lyrics);
        return lyrics;
    }
    return {};
}

std::vector<uint8_t> ReadCoverBytes(const Track& t) {
    if (!t.cover.externalPath.empty()) {
        FileReader r(PathFromUtf8(t.cover.externalPath));
        if (!r.ok() || r.size > 32ull * 1024 * 1024) return {};
        return r.bytes(0, (size_t)r.size);
    }
    if (t.cover.size == 0) return {};
    FileReader r(PathFromUtf8(t.path));
    if (!r.ok() || t.cover.size > 32u * 1024 * 1024) return {};
    return r.bytes(t.cover.offset, t.cover.size);
}

std::string FindFolderCover(const fs::path& audioFile) {
    static const wchar_t* names[] = {L"cover",    L"folder",        L"front",  L"album",
                                     L"albumart", L"albumartsmall", L"artwork"};
    static const wchar_t* exts[] = {L".jpg", L".jpeg", L".png"};
    std::error_code ec;
    fs::path dir = audioFile.parent_path();
    for (auto n : names)
        for (auto e : exts) {
            fs::path p = dir / (std::wstring(n) + e);
            if (fs::exists(p, ec)) return PathToUtf8(p);
        }
    return {};
}

}  // namespace vw
