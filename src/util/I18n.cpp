// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "util/I18n.h"

#include "json/json.hpp"
#include "util/Text.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace vw {
namespace {

// The resource id of a language's file in app.rc is 1000 plus its place in this table.
constexpr int kResourceBase = 1000;

constexpr std::array<Language, 35> kLanguages{{
    {"en", L"English", "English", PluralRule::OneOther, false},
    {"es", L"Español", "Spanish", PluralRule::OneOther, false},
    {"fr", L"Français", "French", PluralRule::ZeroOneOne, false},
    {"de", L"Deutsch", "German", PluralRule::OneOther, false},
    {"pt-BR", L"Português (Brasil)", "Portuguese (Brazil)", PluralRule::ZeroOneOne, false},
    {"pt-PT", L"Português (Portugal)", "Portuguese (Portugal)", PluralRule::OneOther, false},
    {"it", L"Italiano", "Italian", PluralRule::OneOther, false},
    {"ru", L"Русский", "Russian", PluralRule::EastSlavic, false},
    {"uk", L"Українська", "Ukrainian", PluralRule::EastSlavic, false},
    {"pl", L"Polski", "Polish", PluralRule::Polish, false},
    {"nl", L"Nederlands", "Dutch", PluralRule::OneOther, false},
    {"tr", L"Türkçe", "Turkish", PluralRule::OneOther, false},
    {"sv", L"Svenska", "Swedish", PluralRule::OneOther, false},
    {"da", L"Dansk", "Danish", PluralRule::OneOther, false},
    {"nb", L"Norsk bokmål", "Norwegian", PluralRule::OneOther, false},
    {"fi", L"Suomi", "Finnish", PluralRule::OneOther, false},
    {"cs", L"Čeština", "Czech", PluralRule::Czech, false},
    {"ro", L"Română", "Romanian", PluralRule::Romanian, false},
    {"hu", L"Magyar", "Hungarian", PluralRule::OneOther, false},
    {"el", L"Ελληνικά", "Greek", PluralRule::OneOther, false},
    {"id", L"Bahasa Indonesia", "Indonesian", PluralRule::Other, false},
    {"ms", L"Bahasa Melayu", "Malay", PluralRule::Other, false},
    {"ja", L"日本語", "Japanese", PluralRule::Other, false},
    {"ko", L"한국어", "Korean", PluralRule::Other, false},
    {"zh-Hans", L"简体中文", "Chinese (Simplified)", PluralRule::Other, false},
    {"zh-Hant", L"繁體中文", "Chinese (Traditional)", PluralRule::Other, false},
    {"th", L"ไทย", "Thai", PluralRule::Other, false},
    {"vi", L"Tiếng Việt", "Vietnamese", PluralRule::Other, false},
    {"hi", L"हिन्दी", "Hindi", PluralRule::ZeroOneOne, false},
    {"bn", L"বাংলা", "Bengali", PluralRule::ZeroOneOne, false},
    {"ta", L"தமிழ்", "Tamil", PluralRule::OneOther, false},
    {"ar", L"العربية", "Arabic", PluralRule::Arabic, true},
    {"he", L"עברית", "Hebrew", PluralRule::Hebrew, true},
    {"fa", L"فارسی", "Persian", PluralRule::ZeroOneOne, true},
    {"ur", L"اردو", "Urdu", PluralRule::OneOther, true},
}};

// One translated text: its forms in the language's plural order (a plain text has one form).
struct Entry {
  std::vector<std::string> utf8;
  std::vector<std::wstring> wide;
};
struct Catalog {
  const Language* language = &kLanguages[0];
  std::unordered_map<std::string, Entry> texts;
};

std::atomic<std::shared_ptr<const Catalog>>& Current() {
  static std::atomic<std::shared_ptr<const Catalog>> current{std::make_shared<const Catalog>()};
  return current;
}

std::string ResourceText(int id) {
  HMODULE const module = GetModuleHandleW(nullptr);
  HRSRC const found = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
  HGLOBAL const loaded = found != nullptr ? LoadResource(module, found) : nullptr;
  if (loaded == nullptr) return {};
  std::string_view bytes(static_cast<const char*>(LockResource(loaded)),
                         SizeofResource(module, found));
  if (bytes.starts_with("\xEF\xBB\xBF")) bytes.remove_prefix(3);
  return std::string(bytes);
}

std::shared_ptr<const Catalog> Load(size_t index) {
  auto catalog = std::make_shared<Catalog>();
  catalog->language = &kLanguages[index];
  if (index == 0) return catalog;  // English is the source text itself
  auto const parsed = nlohmann::json::parse(ResourceText(kResourceBase + static_cast<int>(index)),
                                            nullptr, false);
  if (parsed.is_discarded() || !parsed.contains("strings") || !parsed["strings"].is_object())
    return nullptr;
  auto const forms = static_cast<size_t>(PluralForms(kLanguages[index].plural));
  for (auto const& [key, value] : parsed["strings"].items()) {
    Entry entry;
    if (value.is_string()) {
      entry.utf8.push_back(value.get<std::string>());
    } else if (value.is_array() && value.size() == forms) {
      for (auto const& form : value) {
        if (!form.is_string()) { entry.utf8.clear(); break; }
        entry.utf8.push_back(form.get<std::string>());
      }
    }
    if (entry.utf8.empty()) continue;
    for (auto const& text : entry.utf8) entry.wide.push_back(Widen(text));
    catalog->texts.emplace(key, std::move(entry));
  }
  return catalog;
}

const Entry* Find(const Catalog& catalog, const std::string& key) {
  auto const found = catalog.texts.find(key);
  return found == catalog.texts.end() ? nullptr : &found->second;
}

std::string PluralKey(std::string_view one, std::string_view other) {
  std::string key(one);
  key += '|';
  key += other;
  return key;
}

}  // namespace

std::span<const Language> Languages() { return kLanguages; }

int LanguageIndex(std::string_view code) {
  for (size_t i = 0; i < kLanguages.size(); ++i)
    if (code == kLanguages[i].code) return static_cast<int>(i);
  return -1;
}

const Language& CurrentLanguage() { return *Current().load()->language; }

bool SetLanguage(std::string_view code) {
  int const index = LanguageIndex(code);
  if (index < 0) return false;
  auto catalog = Load(static_cast<size_t>(index));
  if (catalog == nullptr) return false;
  Current().store(std::move(catalog));
  return true;
}

int PluralForms(PluralRule rule) {
  switch (rule) {
    case PluralRule::Other: return 1;
    case PluralRule::OneOther:
    case PluralRule::ZeroOneOne: return 2;
    case PluralRule::Arabic: return 6;
    default: return 3;
  }
}

int PluralIndex(PluralRule rule, long long n) {
  long long const m = n < 0 ? -n : n;
  long long const m10 = m % 10;
  long long const m100 = m % 100;
  switch (rule) {
    case PluralRule::Other: return 0;
    case PluralRule::OneOther: return m == 1 ? 0 : 1;
    case PluralRule::ZeroOneOne: return m <= 1 ? 0 : 1;
    case PluralRule::EastSlavic:
      if (m10 == 1 && m100 != 11) return 0;
      if (m10 >= 2 && m10 <= 4 && (m100 < 12 || m100 > 14)) return 1;
      return 2;
    case PluralRule::Polish:
      if (m == 1) return 0;
      if (m10 >= 2 && m10 <= 4 && (m100 < 12 || m100 > 14)) return 1;
      return 2;
    case PluralRule::Czech:
      if (m == 1) return 0;
      return m >= 2 && m <= 4 ? 1 : 2;
    case PluralRule::Romanian:
      if (m == 1) return 0;
      return m == 0 || (m100 >= 2 && m100 <= 19) ? 1 : 2;
    case PluralRule::Arabic:
      if (m == 0) return 0;
      if (m == 1) return 1;
      if (m == 2) return 2;
      if (m100 >= 3 && m100 <= 10) return 3;
      return m100 >= 11 ? 4 : 5;
    case PluralRule::Hebrew:
      if (m == 1) return 0;
      return m == 2 ? 1 : 2;
  }
  return 0;
}

std::string Tr(std::string_view english) {
  auto const catalog = Current().load();
  if (auto const* entry = Find(*catalog, std::string(english))) return entry->utf8[0];
  return std::string(english);
}

const wchar_t* TrP(const wchar_t* english) {
  static std::mutex lock;
  static std::unordered_map<std::wstring, std::wstring> kept;
  std::wstring key = Widen(CurrentLanguage().code);
  key += L'\x1';
  key += english;
  std::lock_guard guard(lock);
  auto it = kept.find(key);
  if (it == kept.end()) it = kept.emplace(std::move(key), Tr(std::wstring_view(english))).first;
  return it->second.c_str();
}

std::wstring Tr(std::wstring_view english) {
  auto const catalog = Current().load();
  if (catalog->texts.empty()) return std::wstring(english);
  if (auto const* entry = Find(*catalog, Narrow(std::wstring(english)))) return entry->wide[0];
  return std::wstring(english);
}

std::string TrN(long long n, std::string_view one, std::string_view other) {
  auto const catalog = Current().load();
  std::string text(n == 1 || n == -1 ? one : other);
  if (auto const* entry = Find(*catalog, PluralKey(one, other))) {
    auto const index = static_cast<size_t>(PluralIndex(catalog->language->plural, n));
    if (index < entry->utf8.size()) text = entry->utf8[index];
  }
  return i18n_detail::Format(text, n == 1 ? one : other, std::make_format_args(n));
}

std::wstring TrN(long long n, std::wstring_view one, std::wstring_view other) {
  auto const catalog = Current().load();
  std::wstring text(n == 1 || n == -1 ? one : other);
  if (!catalog->texts.empty()) {
    if (auto const* entry = Find(*catalog, PluralKey(Narrow(std::wstring(one)),
                                                     Narrow(std::wstring(other))))) {
      auto const index = static_cast<size_t>(PluralIndex(catalog->language->plural, n));
      if (index < entry->wide.size()) text = entry->wide[index];
    }
  }
  return i18n_detail::Format(text, n == 1 ? one : other, std::make_wformat_args(n));
}

namespace i18n_detail {
std::wstring Format(const std::wstring& text, std::wstring_view english, std::wformat_args args) {
  try {
    return std::vformat(text, args);
  } catch (const std::format_error&) {  // a translation with a broken placeholder
    try {
      return std::vformat(english, args);
    } catch (const std::format_error&) {
      return std::wstring(english);
    }
  }
}

std::string Format(const std::string& text, std::string_view english, std::format_args args) {
  try {
    return std::vformat(text, args);
  } catch (const std::format_error&) {
    try {
      return std::vformat(english, args);
    } catch (const std::format_error&) {
      return std::string(english);
    }
  }
}
}  // namespace i18n_detail

}  // namespace vw
