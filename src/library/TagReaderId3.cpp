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

Id3Tag ParseId3Header(FileReader const& r, uint64_t at) {
    Id3Tag t;
    uint8_t h[10];
    if (!r.read(at, h, 10) || std::memcmp(h, "ID3", 3) != 0) return t;
    if (h[3] < 2 || h[3] > 4) return t;
    t.ver = h[3];
    t.flags = h[5];
    uint64_t const size = synchsafe(h + 6);
    t.end = at + 10 + size + ((t.ver == 4 && ((t.flags & 0x10u) != 0u)) ? 10 : 0);
    t.end = std::min(t.end, r.size);
    t.ok = true;
    return t;
}

std::vector<uint8_t> Deunsync(const std::vector<uint8_t>& in) {
    std::vector<uint8_t> out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        out.push_back(in[i]);
        if (in[i] == 0xFFu && i + 1 < in.size() && in[i + 1] == 0x00u) ++i;
    }
    return out;
}

std::string MapV22(const std::string& id) {
    static const std::map<std::string, std::string> m = {
        {"TT2", "TIT2"}, {"TP1", "TPE1"}, {"TAL", "TALB"}, {"TP2", "TPE2"}, {"TCO", "TCON"},
        {"TYE", "TYER"}, {"TRK", "TRCK"}, {"TPA", "TPOS"}, {"ULT", "USLT"}, {"PIC", "APIC"}};
    auto const it = m.find(id);
    return it == m.end() ? id : it->second;
}

// Splits an ID3 text block (first byte = encoding) into its NUL-separated values.
std::vector<std::string> DecodeId3Strings(const uint8_t* d, size_t n, size_t start) {
    std::vector<std::string> out;
    if (n <= start) return out;
    uint8_t enc = d[start];
    size_t const p = start + 1;
    auto const emit8 = [&](size_t a, size_t b, bool latin) {
        std::string s(reinterpret_cast<const char*>(d) + a, b - a);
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
        auto const emit16 = [&](size_t a, size_t b) {
            size_t s = a;
            bool be = (enc == 2);
            if (b - s >= 2) {
                if (d[s] == 0xFFu && d[s + 1] == 0xFEu) {
                    be = false;
                    s += 2;
                } else if (d[s] == 0xFEu && d[s + 1] == 0xFFu) {
                    be = true;
                    s += 2;
                }
            }
            if (b > s)
                out.push_back(StripNuls(
                    Utf16ToUtf8(reinterpret_cast<const char*>(d) + s, (b - s) & ~static_cast<size_t>(1), be)));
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

std::string ReadId3Lyrics(const FileReader& r) {
    Id3Tag const tag = ParseId3Header(r);
    if (!tag.ok) return {};
    std::string result;
    ForEachId3Frame(r, tag, [&](const Id3FrameInfo& f) {
        if (f.id != "USLT" || f.size < 5) return true;
        std::vector<uint8_t> d = r.bytes(f.dataOff, std::min<size_t>(f.size, 1u << 20u));
        if (f.unsync) d = Deunsync(d);
        if (d.size() < 5) return true;
        uint8_t const enc = d[0];
        size_t const p = SkipId3String(d.data(), d.size(), 4, enc);
        if (p >= d.size()) return true;
        // Re-pack as "encoding byte + text" so the shared decoder can handle it.
        std::vector<uint8_t> text;
        text.push_back(enc);
        text.insert(text.end(), d.begin() + static_cast<long>(p), d.end());
        auto v = DecodeId3Strings(text.data(), text.size());
        // A lyrics body may legitimately contain NULs only at the end, so everything is one value.
        std::string joined;
        for (size_t i = 0; i < v.size(); ++i) {
            if (i) joined += '\n';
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

}  // namespace vw::tags
