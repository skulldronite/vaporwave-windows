#pragma once
// Small UTF-8 / UTF-16 / case-folding helpers. Every string in the app is UTF-8; only the Win32 and
// file APIs ever see wide strings.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace vw {

std::wstring Widen(const std::string& utf8);
std::string Narrow(const std::wstring& wide);

// Unicode-aware lower casing (via the OS), used for sorting, searching and grouping keys.
std::string Lower(const std::string& utf8);

inline std::filesystem::path PathFromUtf8(const std::string& utf8) {
    return std::filesystem::path(Widen(utf8));
}
inline std::string PathToUtf8(const std::filesystem::path& p) {
    return Narrow(p.wstring());
}

// Converts text in a legacy single byte code page (ISO-8859-1 / Windows-1252) to UTF-8.
bool IsValidUtf8(const char* data, size_t len);
std::string Latin1ToUtf8(const char* data, size_t len);
std::string Utf16ToUtf8(const char* data, size_t len, bool bigEndian);

std::string Trim(const std::string& s);
std::vector<std::string> Split(const std::string& s, char sep);
bool EqualsNoCase(const std::string& a, const std::string& b);
bool ContainsNoCase(const std::string& haystackLower, const std::string& needleLower);

// Case-insensitive ordering of two UTF-8 strings (used by every sort).
int CompareNoCase(const std::string& a, const std::string& b);

// Stable 64 bit FNV-1a hash.
uint64_t Fnv1a64(const std::string& s);

// "3:07" or "1:02:03".
std::string FormatDuration(double seconds);
std::string FormatTotalDuration(double seconds);
std::string FormatFileSize(uint64_t bytes);

}  // namespace vw
