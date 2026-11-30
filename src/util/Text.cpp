#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

namespace vw {

namespace {

int WindowsTextLength(size_t length) {
    if (length > static_cast<size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("Text exceeds the Windows API length limit");
    return static_cast<int>(length);
}

long long RoundedSeconds(double seconds) {
    if (std::isnan(seconds) || seconds <= 0.0) return 0;
    if (seconds >= static_cast<double>(std::numeric_limits<long long>::max()))
        return std::numeric_limits<long long>::max();
    return std::llround(seconds);
}

}  // namespace

std::wstring Widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), WindowsTextLength(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    if (MultiByteToWideChar(CP_UTF8, 0, s.data(), WindowsTextLength(s.size()), w.data(), n) != n) return {};
    return w;
}

std::string Narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), WindowsTextLength(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string s(static_cast<size_t>(n), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, w.data(), WindowsTextLength(w.size()), s.data(), n, nullptr, nullptr) != n)
        return {};
    return s;
}

std::string Lower(const std::string& s) {
    bool ascii = true;
    for (const unsigned char c : s)
        if (c >= 0x80) {
            ascii = false;
            break;
        }
    if (ascii) {
        std::string r = s;
        for (auto& c : r)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
        return r;
    }
    std::wstring w = Widen(s);
    if (!w.empty() && CharLowerBuffW(w.data(), static_cast<DWORD>(w.size())) == 0) return {};
    return Narrow(w);
}

bool IsValidUtf8(const char* s, size_t n) {
    size_t i = 0;
    while (i < n) {
        const auto c = static_cast<unsigned char>(s[i]);
        size_t extra = 0;
        unsigned int codePoint = c;
        if (c < 0x80u) {
            ++i;
            continue;
        }
        if (c >= 0xC2u && c <= 0xDFu) {
            extra = 1;
            codePoint &= 0x1Fu;
        } else if (c >= 0xE0u && c <= 0xEFu) {
            extra = 2;
            codePoint &= 0x0Fu;
        } else if (c >= 0xF0u && c <= 0xF4u) {
            extra = 3;
            codePoint &= 0x07u;
        } else {
            return false;
        }
        if (extra >= n - i) return false;
        for (size_t k = 1; k <= extra; ++k) {
            const auto next = static_cast<unsigned char>(s[i + k]);
            if ((next & 0xC0u) != 0x80u) return false;
            codePoint = (codePoint << 6u) | (next & 0x3Fu);
        }
        if ((extra == 2 && codePoint < 0x800u) || (extra == 3 && codePoint < 0x10000u) ||
            (codePoint >= 0xD800u && codePoint <= 0xDFFFu) || codePoint > 0x10FFFFu)
            return false;
        i += extra + 1;
    }
    return true;
}

std::string Latin1ToUtf8(const char* d, size_t len) {
    // Windows-1252 is what taggers that write "ISO-8859-1" really mean.
    std::wstring w(len, L'\0');
    if (len != 0 && MultiByteToWideChar(1252, 0, d, WindowsTextLength(len), w.data(), WindowsTextLength(len)) == 0)
        return {};
    return Narrow(w);
}

std::string Utf16ToUtf8(const char* d, size_t len, bool be) {
    const size_t n = len / 2;
    std::wstring w(n, L'\0');
    for (size_t i = 0; i < n; ++i) {
        const unsigned int a = static_cast<unsigned char>(d[2 * i]);
        const unsigned int b = static_cast<unsigned char>(d[2 * i + 1]);
        w[i] = be ? static_cast<wchar_t>((a << 8u) | b) : static_cast<wchar_t>((b << 8u) | a);
    }
    return Narrow(w);
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && static_cast<unsigned char>(s[a]) <= ' ')
        ++a;
    while (b > a && static_cast<unsigned char>(s[b - 1]) <= ' ')
        --b;
    return s.substr(a, b - a);
}

std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        const size_t p = s.find(sep, start);
        if (p == std::string::npos) {
            out.push_back(s.substr(start));
            break;
        }
        out.push_back(s.substr(start, p - start));
        start = p + 1;
    }
    return out;
}

bool EqualsNoCase(const std::string& a, const std::string& b) {
    return Lower(a) == Lower(b);
}

bool ContainsNoCase(const std::string& hl, const std::string& nl) {
    return hl.find(nl) != std::string::npos;
}

int CompareNoCase(const std::string& a, const std::string& b) {
    const std::wstring wa = Widen(a), wb = Widen(b);
    const int r =
        CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS, wa.c_str(),
                        WindowsTextLength(wa.size()), wb.c_str(), WindowsTextLength(wb.size()), nullptr, nullptr, 0);
    return r == 0 ? 0 : r - 2;  // CSTR_LESS_THAN=1, EQUAL=2, GREATER=3
}

uint64_t Fnv1a64(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (const unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

std::string FormatDuration(double seconds) {
    const auto t = RoundedSeconds(seconds);
    const auto h = t / 3600;
    const auto m = (t % 3600) / 60;
    const auto s = t % 60;
    if (h > 0) return std::format("{}:{:02}:{:02}", h, m, s);
    return std::format("{}:{:02}", m, s);
}

std::string FormatTotalDuration(double seconds) {
    const auto t = RoundedSeconds(seconds);
    const auto h = t / 3600;
    const auto m = (t % 3600) / 60;
    if (h > 0) return std::format("{} hr {} min", h, m);
    return std::format("{} min", m);
}

std::string FormatFileSize(uint64_t bytes) {
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    if (mb >= 1.0) return std::format("{:.1f} MB", mb);
    return std::format("{:.0f} KB", static_cast<double>(bytes) / 1024.0);
}

}  // namespace vw
