#include "library/Lyrics.h"

#include "library/TagReader.h"
#include "util/Text.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <fstream>

namespace vw {

namespace fs = std::filesystem;

int Lyrics::activeIndex(double t) const {
    if (lines.empty()) return -1;
    int lo = 0, hi = static_cast<int>(lines.size()) - 1, ans = -1;
    while (lo <= hi) {
        int const mid = (lo + hi) / 2;
        if (lines[mid].timeSec <= t) {
            ans = mid;
            lo = mid + 1;
        } else
            hi = mid - 1;
    }
    return ans;
}

namespace {

bool ParseTimeTag(const std::string& in, double& out) {
    // mm:ss, mm:ss.x, mm:ss.xx, mm:ss.xxx (also ':' as the fraction separator), 1-3 digit minutes.
    size_t i = 0;
    const size_t n = in.size();
    int minutes = 0, md = 0;
    while (i < n && in[i] >= '0' && in[i] <= '9' && md < 4) {
        minutes = minutes * 10 + (in[i] - '0');
        ++i;
        ++md;
    }
    if (md == 0 || i >= n || in[i] != ':') return false;
    ++i;
    int sd = 0, seconds = 0;
    while (i < n && in[i] >= '0' && in[i] <= '9' && sd < 2) {
        seconds = seconds * 10 + (in[i] - '0');
        ++i;
        ++sd;
    }
    if (sd != 2) return false;
    double frac = 0;
    if (i < n) {
        if (in[i] != '.' && in[i] != ':') return false;
        ++i;
        double scale = 0.1;
        int fd = 0;
        while (i < n && in[i] >= '0' && in[i] <= '9' && fd < 3) {
            frac += (in[i] - '0') * scale;
            scale /= 10;
            ++i;
            ++fd;
        }
        if (fd == 0 || i != n) return false;
    }
    out = minutes * 60.0 + seconds + frac;
    return true;
}

}  // namespace

std::vector<LyricLine> ParseLrc(const std::string& text) {
    std::vector<LyricLine> out;
    double offsetSec = 0.0;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t const nl = text.find('\n', pos);
        const std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        pos = nl == std::string::npos ? text.size() + 1 : nl + 1;

        std::vector<double> times;
        size_t i = 0;
        for (;;) {
            while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r'))
                ++i;
            if (i >= line.size() || line[i] != '[') break;
            size_t const close = line.find(']', i);
            if (close == std::string::npos) break;
            const std::string inner = line.substr(i + 1, close - i - 1);
            double t = 0;
            if (ParseTimeTag(inner, t))
                times.push_back(t);
            else {
                std::string const low = Lower(inner);
                if (low.starts_with("offset:")) {
                    const char* first = inner.data() + 7;
                    const char* last = inner.data() + inner.size();
                    if (first != last && *first == '+') ++first;
                    double milliseconds = 0;
                    const auto [end, error] = std::from_chars(first, last, milliseconds);
                    if (error == std::errc{} && end == last && std::isfinite(milliseconds))
                        offsetSec = milliseconds / 1000.0;
                }
                // other metadata tags are ignored
                if (times.empty()) {
                    i = close + 1;
                    continue;
                }
            }
            i = close + 1;
        }
        if (times.empty()) continue;
        const std::string body = line.substr(i);
        // Strip enhanced-LRC word timestamps like <00:12.34>.
        std::string clean;
        for (size_t k = 0; k < body.size(); ++k) {
            if (body[k] == '<') {
                size_t const e = body.find('>', k);
                if (e != std::string::npos && e - k <= 10) {
                    k = e;
                    continue;
                }
            }
            clean.push_back(body[k]);
        }
        clean = Trim(clean);
        if (clean.empty()) continue;
        for (double const t : times)
            out.push_back({.timeSec = t, .text = clean});
    }
    for (auto& l : out)
        l.timeSec = std::max(0.0, l.timeSec + offsetSec);
    std::ranges::stable_sort(out, [](const LyricLine& a, const LyricLine& b) { return a.timeSec < b.timeSec; });
    return out;
}

std::string DecodeTextFile(const std::vector<uint8_t>& b) {
    if (b.size() >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF)
        return {reinterpret_cast<const char*>(b.data()) + 3, b.size() - 3};
    if (b.size() >= 2 && b[0] == 0xFF && b[1] == 0xFE)
        return Utf16ToUtf8(reinterpret_cast<const char*>(b.data()) + 2, b.size() - 2, false);
    if (b.size() >= 2 && b[0] == 0xFE && b[1] == 0xFF)
        return Utf16ToUtf8(reinterpret_cast<const char*>(b.data()) + 2, b.size() - 2, true);
    std::string s(reinterpret_cast<const char*>(b.data()), b.size());
    bool const valid = IsValidUtf8(s.data(), s.size());
    return valid ? s : Latin1ToUtf8(s.data(), s.size());
}

namespace {

Lyrics FromText(const std::string& text) {
    Lyrics l;
    auto lines = ParseLrc(text);
    if (lines.size() >= 2) {
        l.has = l.synced = true;
        l.lines = std::move(lines);
        return l;
    }
    std::string const plain = Trim(text);
    if (!plain.empty()) {
        l.has = true;
        l.plain = plain;
    }
    return l;
}

}  // namespace

Lyrics LoadLyrics(const Track& t) {
    fs::path const p = PathFromUtf8(t.path);
    for (const wchar_t* ext : {L".lrc", L".LRC", L".Lrc"}) {
        fs::path lrc = p;
        lrc.replace_extension(ext);
        std::error_code ec;
        if (!fs::exists(lrc, ec)) continue;
        std::ifstream f(lrc, std::ios::binary);
        if (!f) continue;
        std::vector<uint8_t> const bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (bytes.size() > size_t{4} * 1024 * 1024) continue;
        Lyrics l = FromText(DecodeTextFile(bytes));
        if (l.has) return l;
    }
    // Plain .txt next to the file is not used on purpose: it is far more often a tracklist than lyrics.
    std::string const embedded = ReadEmbeddedLyrics(p);
    if (!embedded.empty()) return FromText(embedded);
    return {};
}

}  // namespace vw
