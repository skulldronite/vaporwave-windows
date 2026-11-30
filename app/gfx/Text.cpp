#include "gfx/Text.h"

#include "util/Log.h"

namespace cr {

void TextEngine::init(Gfx* gfx) {
    m_gfx = gfx;
}

void TextEngine::gfxChanged() {
    m_formats.clear();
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
    if (FAILED(b->CreateFontSet(&fs)) || FAILED(m_gfx->dw()->CreateFontCollectionFromFontSet(fs.Get(), &col)))
        return false;
    m_collections[family] = col;
    m_formats.clear();
    return true;
}

bool TextEngine::hasSystemFont(const wchar_t* family) {
    ComPtr<IDWriteFontCollection> sys;
    if (FAILED(m_gfx->dw()->GetSystemFontCollection(&sys, FALSE))) return false;
    UINT32 idx = 0;
    BOOL ex = FALSE;
    sys->FindFamilyName(family, &idx, &ex);
    return ex != FALSE;
}

IDWriteTextFormat* TextEngine::format(const TextStyle& s) {
    wchar_t key[160];
    swprintf_s(key, L"%s|%.2f|%d|%d|%d", s.family, s.size, s.weight, (int)s.align, (int)s.trim);
    auto it = m_formats.find(key);
    if (it != m_formats.end()) return it->second.Get();
    IDWriteFontCollection* col = nullptr;
    auto c = m_collections.find(s.family);
    if (c != m_collections.end()) col = c->second.Get();
    ComPtr<IDWriteTextFormat> f;
    if (FAILED(m_gfx->dw()->CreateTextFormat(s.family, col, (DWRITE_FONT_WEIGHT)s.weight, DWRITE_FONT_STYLE_NORMAL,
                                             DWRITE_FONT_STRETCH_NORMAL, s.size, L"en-us", &f)))
        return nullptr;
    f->SetTextAlignment(s.align);
    if (s.trim) {
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        if (!m_ellipsis) m_gfx->dw()->CreateEllipsisTrimmingSign(f.Get(), &m_ellipsis);
        DWRITE_TRIMMING t{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        f->SetTrimming(&t, m_ellipsis.Get());
    }
    m_formats[key] = f;
    return f.Get();
}

ComPtr<IDWriteTextLayout> TextEngine::layout(const std::wstring& text, const TextStyle& style, float maxWidth,
                                             float maxHeight) {
    wchar_t head[200];
    swprintf_s(head, L"%s|%.2f|%d|%d|%d|%.1f|%.1f|", style.family, style.size, style.weight, (int)style.align,
               (int)style.trim, maxWidth, maxHeight);
    std::wstring key = head + text;
    auto it = m_layouts.find(key);
    if (it != m_layouts.end()) {
        m_lru.erase(it->second.it);
        m_lru.push_front(key);
        it->second.it = m_lru.begin();
        return it->second.layout;
    }
    IDWriteTextFormat* f = format(style);
    if (!f) return nullptr;
    ComPtr<IDWriteTextLayout> l;
    if (FAILED(m_gfx->dw()->CreateTextLayout(text.c_str(), (UINT32)text.size(), f, maxWidth, maxHeight, &l)))
        return nullptr;
    m_lru.push_front(key);
    m_layouts[key] = Entry{l, m_lru.begin()};
    while (m_layouts.size() > m_cap) {
        m_layouts.erase(m_lru.back());
        m_lru.pop_back();
    }
    return l;
}

DWRITE_TEXT_METRICS TextEngine::measure(const std::wstring& text, const TextStyle& style, float maxWidth) {
    DWRITE_TEXT_METRICS m{};
    if (auto l = layout(text, style, maxWidth)) l->GetMetrics(&m);
    return m;
}

}  // namespace cr
