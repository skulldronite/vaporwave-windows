#pragma once
// Text: text formats (font, size, weight) and a cache of laid-out text. Building a layout is by far the most expensive
// part of drawing text, so layouts are made once per (text, style, width) and reused every frame - the test bench
// showed that rebuilding 400 layouts per frame drops a 144 Hz scene to 59 fps, while cached layouts cost almost
// nothing.
#include "gfx/Gfx.h"

#include <list>
#include <string>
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
    // an extra font loaded straight from a file (no resource-index lookup that can fail on another machine)
    bool loadFontFile(const wchar_t* path, const wchar_t* family);
    bool hasSystemFont(const wchar_t* family);

    // a cached layout of `text` in `style`, wrapped / trimmed at maxWidth DIPs
    ComPtr<IDWriteTextLayout> layout(const std::wstring& text, const TextStyle& style, float maxWidth,
                                     float maxHeight = 10000);
    DWRITE_TEXT_METRICS measure(const std::wstring& text, const TextStyle& style, float maxWidth = 10000);
    void clear();

private:
    IDWriteTextFormat* format(const TextStyle& s);

    Gfx* m_gfx = nullptr;
    std::unordered_map<std::wstring, ComPtr<IDWriteFontCollection1>> m_collections;  // family -> collection
    std::unordered_map<std::wstring, ComPtr<IDWriteTextFormat>> m_formats;
    struct Entry {
        ComPtr<IDWriteTextLayout> layout;
        std::list<std::wstring>::iterator it;
    };
    std::unordered_map<std::wstring, Entry> m_layouts;
    std::list<std::wstring> m_lru;
    ComPtr<IDWriteInlineObject> m_ellipsis;
    size_t m_cap = 4096;
};

}  // namespace cr
