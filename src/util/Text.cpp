#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>

namespace vw {

std::wstring Widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string Narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::string Lower(const std::string& s) {
    bool ascii = true;
    for (unsigned char c : s)
        if (c >= 0x80) {
            ascii = false;
            break;
        }
    if (ascii) {
        std::string r = s;
        for (auto& c : r)
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        return r;
    }
    std::wstring w = Widen(s);
    if (!w.empty()) CharLowerBuffW(w.data(), (DWORD)w.size());
    return Narrow(w);
}

bool IsValidUtf8(const char* s, size_t n) {
    size_t i = 0;
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        size_t extra;
        if (c < 0x80)
            extra = 0;
        else if ((c & 0xE0) == 0xC0)
            extra = 1;
        else if ((c & 0xF0) == 0xE0)
            extra = 2;
        else if ((c & 0xF8) == 0xF0)
            extra = 3;
        else
            return false;
        for (size_t k = 1; k <= extra; ++k)
            if (i + k >= n || ((unsigned char)s[i + k] & 0xC0) != 0x80) return false;
        i += extra + 1;
    }
    return true;
}

std::string Latin1ToUtf8(const char* d, size_t len) {
    // Windows-1252 is what taggers that write "ISO-8859-1" really mean.
    std::wstring w((size_t)len, L'\0');
    if (len) MultiByteToWideChar(1252, 0, d, (int)len, w.data(), (int)len);
    return Narrow(w);
}

std::string Utf16ToUtf8(const char* d, size_t len, bool be) {
    size_t n = len / 2;
    std::wstring w(n, L'\0');
    for (size_t i = 0; i < n; ++i) {
        unsigned char a = (unsigned char)d[2 * i], b = (unsigned char)d[2 * i + 1];
        w[i] = be ? (wchar_t)((a << 8) | b) : (wchar_t)((b << 8) | a);
    }
    return Narrow(w);
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ')
        ++a;
    while (b > a && (unsigned char)s[b - 1] <= ' ')
        --b;
    return s.substr(a, b - a);
}

std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        size_t p = s.find(sep, start);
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
    std::wstring wa = Widen(a), wb = Widen(b);
    int r = CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS, wa.c_str(),
                            (int)wa.size(), wb.c_str(), (int)wb.size(), nullptr, nullptr, 0);
    return r == 0 ? 0 : r - 2;  // CSTR_LESS_THAN=1, EQUAL=2, GREATER=3
}

uint64_t Fnv1a64(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

std::string FormatDuration(double seconds) {
    if (seconds < 0) seconds = 0;
    long long t = (long long)(seconds + 0.5);
    long long h = t / 3600, m = (t % 3600) / 60, s = t % 60;
    char buf[32];
    if (h > 0)
        std::snprintf(buf, sizeof buf, "%lld:%02lld:%02lld", h, m, s);
    else
        std::snprintf(buf, sizeof buf, "%lld:%02lld", m, s);
    return buf;
}

std::string FormatTotalDuration(double seconds) {
    long long t = (long long)(seconds + 0.5);
    long long h = t / 3600, m = (t % 3600) / 60;
    char buf[48];
    if (h > 0)
        std::snprintf(buf, sizeof buf, "%lld hr %lld min", h, m);
    else
        std::snprintf(buf, sizeof buf, "%lld min", m);
    return buf;
}

std::string FormatFileSize(uint64_t bytes) {
    char buf[32];
    double mb = (double)bytes / (1024.0 * 1024.0);
    if (mb >= 1.0)
        std::snprintf(buf, sizeof buf, "%.1f MB", mb);
    else
        std::snprintf(buf, sizeof buf, "%.0f KB", (double)bytes / 1024.0);
    return buf;
}

}  // namespace vw
