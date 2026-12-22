// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/Text.h"

#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <numeric>
#include <vector>

namespace cr {

void TextEngine::init(Gfx* gfx) {
  m_gfx = gfx;
}

void TextEngine::gfxChanged() {
  m_formats.clear();
  m_systemFonts.clear();
  clear();
}

void TextEngine::clear() {
  m_layouts.clear();
  m_lru.clear();
}

bool TextEngine::loadFontFile(const wchar_t* path, const wchar_t* family) {
  ComPtr<IDWriteFontSetBuilder1> b;
  ComPtr<IDWriteFontFile> ff;
  if (FAILED(m_gfx->dw()->CreateFontSetBuilder(&b))) return false;
  if (FAILED(m_gfx->dw()->CreateFontFileReference(path, nullptr, &ff))) {
    vw::Log("text: cannot read font file");
    return false;
  }
  if (FAILED(b->AddFontFile(ff.Get()))) return false;
  ComPtr<IDWriteFontSet> fs;
  ComPtr<IDWriteFontCollection1> col;
  if (FAILED(b->CreateFontSet(&fs)) ||
      FAILED(m_gfx->dw()->CreateFontCollectionFromFontSet(fs.Get(), &col)))
    return false;
  m_collections[family] = col;
  m_formats.clear();
  return true;
}

bool TextEngine::hasSystemFont(const wchar_t* family) const {
  auto const known = m_systemFonts.find(std::wstring_view{family});
  if (known != m_systemFonts.end()) return known->second;
  ComPtr<IDWriteFontCollection> sys;
  if (FAILED(m_gfx->dw()->GetSystemFontCollection(&sys, FALSE))) return false;
  UINT32 idx = 0;
  BOOL ex = FALSE;
  sys->FindFamilyName(family, &idx, &ex);
  m_systemFonts.emplace(family, ex != FALSE);
  return ex != FALSE;
}

void TextEngine::syncLocale() {
  std::wstring const wanted = vw::Widen(vw::CurrentLanguage().code);
  if (wanted == m_locale) return;
  m_locale = wanted;
  m_formats.clear();
  clear();
}

IDWriteTextFormat* TextEngine::format(const TextStyle& s) {
  const auto key = std::format(L"{}|{:.2f}|{}|{}|{}|{:.2f}|{}", s.family, s.size, s.weight,
                               static_cast<int>(s.align), s.trim, s.lineHeight, s.maxLines);
  auto const it = m_formats.find(key);
  if (it != m_formats.end()) return it->second.Get();
  IDWriteFontCollection* col = nullptr;
  auto const c = m_collections.find(s.family);
  if (c != m_collections.end()) col = c->second.Get();
  ComPtr<IDWriteTextFormat> f;
  if (FAILED(m_gfx->dw()->CreateTextFormat(s.family, col, static_cast<DWRITE_FONT_WEIGHT>(s.weight),
                                           DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                           s.size, m_locale.c_str(), &f)))
    return nullptr;
  f->SetTextAlignment(s.align);
  if (s.lineHeight > 0)
    f->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, s.lineHeight, s.lineHeight * 0.8f);
  if (s.trim || s.maxLines > 0) {
    if (s.trim) f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (m_ellipsis == nullptr) m_gfx->dw()->CreateEllipsisTrimmingSign(f.Get(), &m_ellipsis);
    DWRITE_TRIMMING const t{
        .granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER, .delimiter = 0, .delimiterCount = 0};
    f->SetTrimming(&t, m_ellipsis.Get());
  }
  m_formats[key] = f;
  return f.Get();
}

ComPtr<IDWriteTextLayout> TextEngine::layout(const std::wstring& text, const TextStyle& style,
                                             float maxWidth, float maxHeight) {
  if (text.size() > std::numeric_limits<UINT32>::max()) return nullptr;
  syncLocale();
  auto const round = [](float value, float scale) {
    return static_cast<std::int32_t>(std::lround(value * scale));
  };
  TextKeyView const key{.text = text,
                        .family = style.family,
                        .size = round(style.size, 100),
                        .lineHeight = round(style.lineHeight, 100),
                        .tracking = round(style.tracking, 100),
                        .maxWidth = round(maxWidth, 10),
                        .maxHeight = round(maxHeight, 10),
                        .weight = style.weight,
                        .maxLines = style.maxLines,
                        .align = static_cast<std::uint8_t>(style.align),
                        .trim = style.trim};
  auto const it = m_layouts.find(key);
  if (it != m_layouts.end()) {
    m_lru.splice(m_lru.begin(), m_lru, it->second.it);  // most recently used, without copying
    return it->second.layout;
  }
  IDWriteTextFormat* f = format(style);
  if (f == nullptr) return nullptr;
  ComPtr<IDWriteTextLayout> l;
  if (FAILED(m_gfx->dw()->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), f,
                                           maxWidth, maxHeight, &l)))
    return nullptr;
  if (style.tracking != 0) {
    ComPtr<IDWriteTextLayout1> spaced;
    if (SUCCEEDED(l.As(&spaced)))
      spaced->SetCharacterSpacing(
          style.tracking / 2, style.tracking / 2, 0,
          DWRITE_TEXT_RANGE{.startPosition = 0, .length = static_cast<UINT32>(text.size())});
  }
  if (style.maxLines > 0) {
    UINT32 count = 0;
    l->GetLineMetrics(nullptr, 0, &count);
    std::vector<DWRITE_LINE_METRICS> lines(count);
    if (count > style.maxLines && SUCCEEDED(l->GetLineMetrics(lines.data(), count, &count))) {
      float const height =
          std::accumulate(lines.begin(), lines.begin() + style.maxLines, 0.0f,
                          [](float sum, const auto& line) { return sum + line.height; });
      l->SetMaxHeight(std::min(maxHeight, height));
    }
  }
  auto const stored = m_layouts.try_emplace(TextKey::Own(key)).first;
  m_lru.push_front(&stored->first);
  stored->second = Entry{.layout = l, .it = m_lru.begin()};
  while (m_layouts.size() > m_cap) {
    auto const oldest = m_layouts.find(*m_lru.back());
    m_lru.pop_back();
    if (oldest != m_layouts.end()) m_layouts.erase(oldest);
  }
  return l;
}

DWRITE_TEXT_METRICS TextEngine::measure(const std::wstring& text, const TextStyle& style,
                                        float maxWidth) {
  DWRITE_TEXT_METRICS m{};
  if (auto const l = layout(text, style, maxWidth)) {
    l->GetMetrics(&m);
    if (style.maxLines > 0) m.height = std::min(m.height, l->GetMaxHeight());
  }
  return m;
}

}  // namespace cr
