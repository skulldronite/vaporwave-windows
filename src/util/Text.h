// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Small UTF-8 / UTF-16 / case-folding helpers. Every string in the app is UTF-8; only the Win32 and
// file APIs ever see wide strings.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace vw {

std::wstring Widen(const std::string& s);
std::string Narrow(const std::wstring& w);

// Unicode-aware lower casing (via the OS), used for sorting, searching and grouping keys.
std::string Lower(const std::string& s);

inline std::filesystem::path PathFromUtf8(const std::string& utf8) {
  return {Widen(utf8)};
}
inline std::string PathToUtf8(const std::filesystem::path& p) {
  return Narrow(p.wstring());
}

// Converts text in a legacy single byte code page (ISO-8859-1 / Windows-1252) to UTF-8.
bool IsValidUtf8(const char* s, size_t n);
std::string Latin1ToUtf8(const char* d, size_t len);
std::string Utf16ToUtf8(const char* d, size_t len, bool be);
// Text from a file's tags: kept when it is valid UTF-8, otherwise read as Windows-1252 (what old
// taggers really wrote). The result is always valid UTF-8.
std::string TagTextToUtf8(const char* d, size_t len);

std::string Trim(const std::string& s);
std::vector<std::string> Split(const std::string& s, char sep);
bool EqualsNoCase(const std::string& a, const std::string& b);
bool ContainsNoCase(const std::string& hl, const std::string& nl);

// Case-insensitive ordering of two UTF-8 strings (used by every sort).
int CompareNoCase(const std::string& a, const std::string& b);

// Stable 64 bit FNV-1a hash.
uint64_t Fnv1a64(const std::string& s);

// "3:07" or "1:02:03".
std::string FormatDuration(double seconds);
std::string FormatTotalDuration(double seconds);
std::string FormatFileSize(uint64_t bytes);

}  // namespace vw
