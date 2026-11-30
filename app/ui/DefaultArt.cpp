#include "ui/DefaultArt.h"

#include <algorithm>

namespace cr {

namespace {
struct Note {
    uint32_t gen = 0;
    ComPtr<ID2D1Geometry> geo;
    ComPtr<ID2D1StrokeStyle> stroke;
    D2D1_RECT_F bounds{};
};
Note g_note;

bool Build(Gfx& g) {
    g_note = Note{};
    g_note.gen = g.generation();
    ComPtr<IDWriteFontCollection> col;
    if (FAILED(g.dw()->GetSystemFontCollection(&col, FALSE))) return false;
    UINT32 idx = 0;
    BOOL ex = FALSE;
    col->FindFamilyName(L"Segoe UI Symbol", &idx, &ex);
    if (!ex) return false;
    ComPtr<IDWriteFontFamily> fam;
    ComPtr<IDWriteFont> font;
    ComPtr<IDWriteFontFace> face;
    if (FAILED(col->GetFontFamily(idx, &fam)) ||
        FAILED(fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                         DWRITE_FONT_STYLE_NORMAL, &font)) ||
        FAILED(font->CreateFontFace(&face)))
        return false;
    UINT32 cp = 0x266A;
    UINT16 glyph = 0;
    face->GetGlyphIndices(&cp, 1, &glyph);
    ComPtr<ID2D1PathGeometry> pg;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(g.d2d()->CreatePathGeometry(&pg)) || FAILED(pg->Open(&sink))) return false;
    if (FAILED(face->GetGlyphRunOutline(100.0f, &glyph, nullptr, nullptr, 1, FALSE, FALSE, sink.Get()))) return false;
    sink->Close();
    ComPtr<ID2D1TransformedGeometry> wide;  // the font's note is tall and narrow: a fuller, wider note reads better
    if (FAILED(g.d2d()->CreateTransformedGeometry(pg.Get(), D2D1::Matrix3x2F::Scale(1.25f, 1.0f), &wide))) return false;
    wide->GetBounds(nullptr, &g_note.bounds);
    g_note.geo = wide;
    g.d2d()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                           D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND),
                               nullptr, 0, &g_note.stroke);
    return true;
}
}  // namespace

void DrawNoArt(Painter& p, Rect r, float radius) {
    Color bg = Pal().dark ? Rgb(0x1F1F28) : Rgb(0xEEECF2);
    Color fg = Pal().dark ? Rgb(0xFFFFFF) : Rgb(0x101014);
    p.fillRound(r, radius, bg);
    if (!g_note.geo || g_note.gen != H()->gfx().generation()) {
        if (!Build(H()->gfx())) return;
    }
    float h = g_note.bounds.bottom - g_note.bounds.top;
    if (h <= 0) return;
    float scale = r.h * 0.52f / h;
    float tx = r.w / 2 - (g_note.bounds.left + g_note.bounds.right) / 2 * scale;
    float ty = r.h / 2 - (g_note.bounds.top + g_note.bounds.bottom) / 2 * scale;
    float lineW = std::max(1.2f, r.h * 0.029f);  // an even stroke whatever the size
    p.strokeGeometry(g_note.geo.Get(), g_note.stroke.Get(), scale, tx, ty, lineW / scale, fg);
}

}  // namespace cr
