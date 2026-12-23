// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Translations. The English text is the key: Tr(L"Restore Defaults") returns the current
// language's version of that sentence, or the English itself when it has none. Texts with numbers
// go through Fmt (reorderable {} placeholders) and TrN (the plural form the language needs).
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>

namespace vw {

// How a language builds its plural forms. The count of forms and what each one means:
//   Other       1  every number                         (Japanese, Chinese, Thai, ...)
//   OneOther    2  1 | the rest                          (English, German, Spanish, ...)
//   ZeroOneOne  2  0 and 1 | the rest                    (French, Brazilian Portuguese, Hindi, ...)
//   EastSlavic  3  1, 21 ... | 2-4, 22-24 ... | the rest (Russian, Ukrainian)
//   Polish      3  1 | 2-4, 22-24 ... | the rest
//   Czech       3  1 | 2-4 | the rest
//   Romanian    3  1 | 0 and 2-19 (mod 100) | the rest
//   Arabic      6  0 | 1 | 2 | 3-10 (mod 100) | 11-99 (mod 100) | the rest
//   Hebrew      3  1 | 2 | the rest
enum class PluralRule : uint8_t {
  Other,
  OneOther,
  ZeroOneOne,
  EastSlavic,
  Polish,
  Czech,
  Romanian,
  Arabic,
  Hebrew
};

struct Language {
  const char* code;           // "en", "pt-BR", "zh-Hans"
  const wchar_t* nativeName;  // how its own speakers write it
  const char* englishName;
  PluralRule plural;
  bool rtl;  // written right to left
};

[[nodiscard]] std::span<const Language> Languages();     // English first, then the others
[[nodiscard]] int LanguageIndex(std::string_view code);  // -1 when unknown
[[nodiscard]] const Language& CurrentLanguage();
// Makes `code` the language of every Tr / Fmt / TrN from now on. False (and nothing changes) when
// the code is unknown or its translation is missing from this build.
bool SetLanguage(std::string_view code);

[[nodiscard]] int PluralForms(PluralRule rule);
[[nodiscard]] int PluralIndex(PluralRule rule, long long n);

// ---- looking texts up ----
[[nodiscard]] std::string Tr(std::string_view english);
[[nodiscard]] std::wstring Tr(std::wstring_view english);
// A counted text: `one` and `other` are the English forms ("{} track", "{} tracks"); the result has
// the count filled in.
[[nodiscard]] std::string TrN(long long n, std::string_view one, std::string_view other);
[[nodiscard]] std::wstring TrN(long long n, std::wstring_view one, std::wstring_view other);

// For APIs that need a `const wchar_t*`: the translated text at an address that stays valid for the
// whole run (each text is kept once per language). Prefer Tr when a std::wstring will do.
[[nodiscard]] const wchar_t* TrP(const wchar_t* english);
// Marks a text that is translated later, where it is shown (static tables cannot call Tr when the
// program starts, before the language is chosen). TrP(table[i]) or Tr(table[i]) does the lookup.
[[nodiscard]] constexpr const wchar_t* TrNoop(const wchar_t* english) noexcept {
  return english;
}
[[nodiscard]] constexpr const char* TrNoop(const char* english) noexcept {
  return english;
}

namespace i18n_detail {
std::wstring Format(const std::wstring& text, std::wstring_view english, std::wformat_args args);
std::string Format(const std::string& text, std::string_view english, std::format_args args);
}  // namespace i18n_detail

// Fmt(L"Showing {} of {}", shown, total): the translated sentence with the values in it.
template <class... Args>
[[nodiscard]] std::wstring Fmt(std::wstring_view english, const Args&... args) {
  return i18n_detail::Format(Tr(english), english, std::make_wformat_args(args...));
}
template <class... Args>
[[nodiscard]] std::string Fmt(std::string_view english, const Args&... args) {
  return i18n_detail::Format(Tr(english), english, std::make_format_args(args...));
}

}  // namespace vw

namespace cr {
using vw::Fmt;
using vw::Tr;
using vw::TrN;
using vw::TrNoop;
using vw::TrP;
}  // namespace cr
