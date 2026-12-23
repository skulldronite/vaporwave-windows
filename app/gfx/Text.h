// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Text: text formats (font, size, weight) and a cache of laid-out text. Building a layout is by far
// the most expensive part of drawing text, so layouts are made once per (text, style, width) and
// reused every frame - the test bench showed that rebuilding 400 layouts per frame drops a 144 Hz
// scene to 59 fps, while cached layouts cost almost nothing.
#include "gfx/Gfx.h"
#include "gfx/TextKey.h"

#include <functional>
#include <list>
#include <string>
#include <string_view>
#include <unordered_map>

namespace cr {

struct TextStyle {
  const wchar_t* family = L"Segoe UI Variable Text";
  float size = 14;
  float lineHeight = 0;   // zero uses the font's natural line spacing
  float tracking = 0;     // extra space between characters, in logical pixels
  unsigned maxLines = 0;  // zero allows all lines
  int weight = 400;       // 400 normal, 600 semi-bold, 700 bold
  DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING;
  bool trim = true;  // single line, "..." when it does not fit
};

class TextEngine {
 public:
  void init(Gfx* gfx);
  void gfxChanged();  // the device was recreated: formats and layouts are rebuilt on demand
  // an extra font loaded straight from a file (no resource-index lookup that can fail on another
  // machine)
  bool loadFontFile(const wchar_t* path, const wchar_t* family);
  bool hasSystemFont(const wchar_t* family) const;

  // a cached layout of `text` in `style`, wrapped / trimmed at maxWidth DIPs
  ComPtr<IDWriteTextLayout> layout(const std::wstring& text, const TextStyle& style, float maxWidth,
                                   float maxHeight = 10000);
  DWRITE_TEXT_METRICS measure(const std::wstring& text, const TextStyle& style,
                              float maxWidth = 10000);
  void clear();
  // The language is written right to left: paragraphs read from the right, and a single line is
  // laid out against the left edge of its box (see Painter::drawText, which mirrors it).
  [[nodiscard]] bool rtl() const { return m_rtl; }

 private:
  IDWriteTextFormat* format(const TextStyle& s);
  static void adaptToMirroredScreen(IDWriteTextLayout& l, const std::wstring& text,
                                    const TextStyle& style);
  // The text locale follows the app language: it picks the right Han glyph shapes (Japanese,
  // Chinese, Korean) and the right fallback font for scripts Segoe UI lacks. A new language drops
  // every cached format and layout.
  void syncLocale();

  Gfx* m_gfx = nullptr;
  std::unordered_map<std::wstring, ComPtr<IDWriteFontCollection1>>
      m_collections;  // family -> collection
  std::unordered_map<std::wstring, ComPtr<IDWriteTextFormat>> m_formats;
  // answers of hasSystemFont: asking DirectWrite for the system font set is far too slow to do for
  // every icon on every frame
  struct WideHash {  // lets the map be searched with a string_view: no string is built per lookup
    using is_transparent = void;
    size_t operator()(std::wstring_view s) const { return std::hash<std::wstring_view>{}(s); }
  };
  mutable std::unordered_map<std::wstring, bool, WideHash, std::equal_to<>> m_systemFonts;
  struct Entry {
    ComPtr<IDWriteTextLayout> layout;
    std::list<const TextKey*>::iterator it{};
  };
  std::unordered_map<TextKey, Entry, TextKeyHash, TextKeyEqual> m_layouts;
  std::list<const TextKey*> m_lru;  // newest first; points at the keys inside m_layouts
  ComPtr<IDWriteInlineObject> m_ellipsis;
  std::wstring m_locale = L"en";
  bool m_rtl = false;
  size_t m_cap = 4096;
};

}  // namespace cr
