// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "library/UserData.h"
#include "util/I18n.h"

#include <array>
#include <set>
#include <string>

namespace vw::tests {
namespace {

// Puts English back whatever happens, so one case cannot change the next.
struct EnglishGuard {
  EnglishGuard() = default;
  EnglishGuard(const EnglishGuard&) = delete;
  EnglishGuard& operator=(const EnglishGuard&) = delete;
  EnglishGuard(EnglishGuard&&) = delete;
  EnglishGuard& operator=(EnglishGuard&&) = delete;
  ~EnglishGuard() { SetLanguage("en"); }
};

void LanguageTable() {
  auto const languages = Languages();
  Check(languages.size() == 35, "35 languages are listed");
  Check(std::string_view(languages[0].code) == "en", "English comes first");
  std::set<std::string> codes;
  for (const Language& language : languages) {
    codes.insert(language.code);
    Check(language.nativeName != nullptr && *language.nativeName != L'\0', "native name set");
    bool const rtl = std::set<std::string>{"ar", "he", "fa", "ur"}.contains(language.code);
    Check(language.rtl == rtl, std::string("right-to-left flag of ") + language.code);
  }
  Check(codes.size() == languages.size(), "language codes are unique");
  Check(LanguageIndex("ja") >= 0 && LanguageIndex("xx") == -1, "codes are found by name");
  Check(Settings{}.language == "en", "English is the default language");
}

void PluralRules() {
  auto const index = [](PluralRule rule, std::initializer_list<long long> counts) {
    std::string out;
    for (long long const n : counts)
      out += std::to_string(PluralIndex(rule, n));
    return out;
  };
  Check(index(PluralRule::Other, {0, 1, 5}) == "000", "one form for Japanese");
  Check(index(PluralRule::OneOther, {0, 1, 2}) == "101", "English: 1 is singular");
  Check(index(PluralRule::ZeroOneOne, {0, 1, 2}) == "001", "French: 0 and 1 are singular");
  Check(index(PluralRule::EastSlavic, {1, 2, 5, 11, 21, 22, 25, 111}) == "01220122",
        "Russian forms");
  Check(index(PluralRule::Polish, {1, 2, 5, 12, 22, 25}) == "012212", "Polish forms");
  Check(index(PluralRule::Czech, {1, 3, 5, 0}) == "0122", "Czech forms");
  Check(index(PluralRule::Romanian, {1, 0, 7, 20, 101}) == "01122", "Romanian forms");
  Check(index(PluralRule::Arabic, {0, 1, 2, 3, 10, 11, 99, 100, 102}) == "012334455",
        "Arabic forms");
  Check(index(PluralRule::Hebrew, {1, 2, 3}) == "012", "Hebrew forms");
  for (PluralRule const rule : {PluralRule::Other, PluralRule::OneOther, PluralRule::ZeroOneOne,
                                PluralRule::EastSlavic, PluralRule::Polish, PluralRule::Czech,
                                PluralRule::Romanian, PluralRule::Arabic, PluralRule::Hebrew})
    for (long long n = -3; n < 250; ++n)
      Check(PluralIndex(rule, n) >= 0 && PluralIndex(rule, n) < PluralForms(rule),
            "plural index stays inside the language's forms");
}

void EnglishFallback() {
  EnglishGuard const guard;
  Check(!SetLanguage("xx"), "an unknown language is refused");
  Check(std::string_view(CurrentLanguage().code) == "en", "and English stays on");
  Check(Tr(L"Never translated") == L"Never translated", "text without a translation stays");
  Check(Tr("Never translated") == "Never translated", "narrow text without one stays");
  Check(std::wstring(TrP(L"Never translated")) == L"Never translated", "TrP keeps it too");
  Check(TrN(1, L"{} track", L"{} tracks") == L"1 track", "singular");
  Check(TrN(0, L"{} track", L"{} tracks") == L"0 tracks", "zero is plural in English");
  Check(TrN(2, "{} song", "{} songs") == "2 songs", "narrow plural");
  Check(Fmt(L"{} of {}", 3, 4) == L"3 of 4", "format fills the values");
  Check(Fmt("{} of {}", 3, 4) == "3 of 4", "narrow format fills the values");
}

void EveryLanguageLoads() {
  EnglishGuard const guard;
  for (const Language& language : Languages()) {
    Check(SetLanguage(language.code), std::string("loads ") + language.code);
    Check(std::string_view(CurrentLanguage().code) == language.code, "and becomes current");
    Check(Fmt(L"{} of {}", 1, 2).find(L'1') != std::wstring::npos, "format still works");
  }
}

// Every shipped catalog really translates: a known text changes, counted texts keep their number.
void CatalogsTranslate() {
  EnglishGuard const guard;
  for (const Language& language : Languages()) {
    if (std::string_view(language.code) == "en") continue;
    SetLanguage(language.code);
    std::string const name = language.code;
    Check(Tr(L"Settings") != L"Settings", name + " translates Settings");
    Check(Tr(L"Play") != L"Play", name + " translates Play");
    // A text too long for one line of the file is stored in parts; it must come back whole.
    std::wstring const longText =
        Tr(L"Copyright (c) 2026 Vishan Karunaratne (skulldronite). Use, modify and redistribute "
           L"Vaporwave's original source code, including in closed-source products, under the "
           L"conditions below. Third-party components retain their own licenses.");
    Check(longText.find(L"Vishan Karunaratne") != std::wstring::npos && longText.size() > 100 &&
              longText.find(L"Use, modify and redistribute") == std::wstring::npos,
          name + " reads a long text stored in parts");
    for (long long const n : {0, 1, 2, 5, 11, 21, 100}) {
      Check(TrN(n, L"{} song", L"{} songs").find(std::to_wstring(n)) != std::wstring::npos,
            name + " keeps the count in a plural text");
    }
  }
}

}  // namespace

std::span<const Case> I18nCases() {
  static const std::array cases{Case{.name = "language-table", .run = LanguageTable},
                                Case{.name = "plural-rules", .run = PluralRules},
                                Case{.name = "english-fallback", .run = EnglishFallback},
                                Case{.name = "every-language-loads", .run = EveryLanguageLoads},
                                Case{.name = "catalogs-translate", .run = CatalogsTranslate}};
  return cases;
}

}  // namespace vw::tests
