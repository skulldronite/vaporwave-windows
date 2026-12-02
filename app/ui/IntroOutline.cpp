#include "ui/IntroOutline.h"

#include <wrl/implements.h>

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace cr::intro_detail {
namespace {
class OutlineSink final
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                          ID2D1SimplifiedGeometrySink> {
public:
    std::vector<std::vector<Point>> contours;
    float origin = 0;
    bool failed = false;
    void STDMETHODCALLTYPE SetFillMode(D2D1_FILL_MODE) override {}
    void STDMETHODCALLTYPE SetSegmentFlags(D2D1_PATH_SEGMENT) override {}
    void STDMETHODCALLTYPE BeginFigure(D2D1_POINT_2F point, D2D1_FIGURE_BEGIN) override {
        m_current.clear();
        m_first = m_last = point;
        append(point.x, point.y);
    }
    void STDMETHODCALLTYPE AddLines(const D2D1_POINT_2F* points, UINT32 count) override {
        for (UINT32 index = 0; index < count; ++index) {
            append(points[index].x, points[index].y);
            m_last = points[index];
        }
    }
    void STDMETHODCALLTYPE AddBeziers(const D2D1_BEZIER_SEGMENT* curves, UINT32 count) override {
        for (UINT32 index = 0; index < count; ++index) {
            auto const& curve = curves[index];
            for (int step = 1; step <= 14; ++step) {
                float const t = static_cast<float>(step) / 14, u = 1 - t;
                append(u * u * u * m_last.x + 3 * u * u * t * curve.point1.x + 3 * u * t * t * curve.point2.x +
                           t * t * t * curve.point3.x,
                       u * u * u * m_last.y + 3 * u * u * t * curve.point1.y + 3 * u * t * t * curve.point2.y +
                           t * t * t * curve.point3.y);
            }
            m_last = curve.point3;
        }
    }
    void STDMETHODCALLTYPE EndFigure(D2D1_FIGURE_END end) override {
        if (end == D2D1_FIGURE_END_CLOSED) append(m_first.x, m_first.y);
        if (!failed && m_current.size() > 1) {
            try {
                contours.push_back(std::move(m_current));
            } catch (std::bad_alloc const&) {
                failed = true;
            }
        }
        m_current.clear();
    }
    HRESULT STDMETHODCALLTYPE Close() override { return failed ? E_OUTOFMEMORY : S_OK; }

private:
    void append(float x, float y) noexcept {
        if (failed) return;
        try {
            m_current.push_back(Point{.x = x + origin, .y = y});
        } catch (std::bad_alloc const&) {
            failed = true;
        }
    }
    std::vector<Point> m_current;
    D2D1_POINT_2F m_first{}, m_last{};
};
class OutlineRenderer final
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                          Microsoft::WRL::ChainInterfaces<IDWriteTextRenderer, IDWritePixelSnapping>> {
public:
    std::vector<std::vector<Point>> contours;
    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* disabled) override {
        *disabled = TRUE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* matrix) override {
        *matrix = DWRITE_MATRIX{.m11 = 1, .m12 = 0, .m21 = 0, .m22 = 1, .dx = 0, .dy = 0};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* scale) override {
        *scale = 1;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT, DWRITE_MEASURING_MODE, DWRITE_GLYPH_RUN const* run,
                                           DWRITE_GLYPH_RUN_DESCRIPTION const*, IUnknown*) override {
        auto const sink = Microsoft::WRL::Make<OutlineSink>();
        if (sink == nullptr) return E_OUTOFMEMORY;
        sink->origin = x;
        HRESULT const result = run->fontFace->GetGlyphRunOutline(run->fontEmSize, run->glyphIndices, run->glyphAdvances,
                                                                 run->glyphOffsets, run->glyphCount, run->isSideways,
                                                                 (run->bidiLevel & 1u) != 0 ? TRUE : FALSE, sink.Get());
        if (FAILED(result) || sink->failed) return FAILED(result) ? result : E_OUTOFMEMORY;
        try {
            contours.insert(contours.end(), sink->contours.begin(), sink->contours.end());
        } catch (std::bad_alloc const&) {
            return E_OUTOFMEMORY;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, DWRITE_UNDERLINE const*, IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, DWRITE_STRIKETHROUGH const*, IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL,
                                               IUnknown*) override {
        return S_OK;
    }
};
bool Outline(const wchar_t* text, float size, float offset, float& advance, Lettering& result) {
    TextStyle style;
    style.family = L"Alex Brush";
    style.size = size;
    style.trim = false;
    auto const layout = H()->text().layout(text, style, 4000);
    if (layout == nullptr) return false;
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return false;
    advance = metrics.widthIncludingTrailingWhitespace;
    auto const renderer = Microsoft::WRL::Make<OutlineRenderer>();
    if (renderer == nullptr || FAILED(layout->Draw(nullptr, renderer.Get(), 0, 0))) return false;
    for (auto& contour : renderer->contours) {
        for (auto& point : contour)
            point.x += offset;
        result.contours.push_back(std::move(contour));
    }
    return !renderer->contours.empty();
}
}  // namespace

bool BuildLettering(Lettering& result) {
    wchar_t executable[32768];
    DWORD const length = GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
    if (length == 0 || length >= std::size(executable)) return false;
    std::wstring file(executable, length);
    size_t const slash = file.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    file.resize(slash + 1);
    file += L"assets\\alex_brush.ttf";
    if (!H()->text().loadFontFile(file.c_str(), L"Alex Brush")) return false;
    result = {};
    float capitalWidth = 0, remainderWidth = 0;
    if (!Outline(L"V", 128 * 1.05f, 0, capitalWidth, result) ||
        !Outline(L"aporwave", 128, capitalWidth, remainderWidth, result))
        return false;
    float left = 1e30f, top = 1e30f, right = -1e30f, bottom = -1e30f;
    float const angle = -15 * 0.0174532925199433f, cosine = std::cos(angle), sine = std::sin(angle);
    for (auto& contour : result.contours) {
        float lengthSum = 0;
        for (size_t index = 0; index < contour.size(); ++index) {
            Point& point = contour[index];
            point = Point{.x = point.x * cosine - point.y * sine, .y = point.x * sine + point.y * cosine};
            left = std::min(left, point.x);
            right = std::max(right, point.x);
            top = std::min(top, point.y);
            bottom = std::max(bottom, point.y);
            if (index > 0) lengthSum += std::hypot(point.x - contour[index - 1].x, point.y - contour[index - 1].y);
        }
        result.lengths.push_back(lengthSum);
        result.total += lengthSum;
    }
    result.bounds = Rect{.x = left, .y = top, .w = right - left, .h = bottom - top};
    return result.total > 0 && result.bounds.w > 0 && result.bounds.h > 0;
}
}  // namespace cr::intro_detail
