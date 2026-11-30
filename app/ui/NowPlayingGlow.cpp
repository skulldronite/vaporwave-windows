#include "core/App.h"
#include "ui/DefaultArt.h"
#include "ui/MatIcons.h"
#include "ui/NowPlayingInternal.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>

namespace cr {

using namespace now_playing_detail;

ComPtr<ID2D1Bitmap1> now_playing_detail::MakeMask(Gfx const& g, float blur) {
    ID2D1DeviceContext* dc = g.dc();
    const UINT M = static_cast<UINT>(GlowMasks::kSize);
    auto const props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    ComPtr<ID2D1Bitmap1> src, dst;
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(M, M), nullptr, 0, props, &src)) ||
        FAILED(dc->CreateBitmap(D2D1::SizeU(M, M), nullptr, 0, props, &dst)))
        return nullptr;
    ComPtr<ID2D1Image> old;
    dc->GetTarget(&old);
    ComPtr<ID2D1SolidColorBrush> white;
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);
    const float a = (GlowMasks::kSize - GlowMasks::kCover) / 2, b = a + GlowMasks::kCover;
    dc->SetTarget(src.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(a, a, b, b), 19, 19), white.Get());
    dc->EndDraw();
    ComPtr<ID2D1Effect> fx;
    dc->CreateEffect(CLSID_D2D1GaussianBlur, &fx);
    fx->SetInput(0, src.Get());
    fx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, blur);
    dc->SetTarget(dst.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    dc->DrawImage(fx.Get());
    dc->EndDraw();
    dc->SetTarget(old.Get());
    return dst;
}

void NowPlayingView::Impl::ensureGlow() {
    const Gfx& g = H()->gfx();
    if ((glow.wide != nullptr) && (glow.tight != nullptr) && glow.gen == g.generation()) return;
    glow.gen = g.generation();
    glow.wide = MakeMask(g, 60.0f);
    glow.tight = MakeMask(g, 18.0f);
}

}  // namespace cr
