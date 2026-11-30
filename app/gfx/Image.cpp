#include "gfx/Image.h"

#include <algorithm>

namespace cr {

static ComPtr<IWICImagingFactory> Factory() {
    ComPtr<IWICImagingFactory> f;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    return f;
}

static DecodedImage Convert(IWICImagingFactory* f, IWICBitmapDecoder* dec, UINT targetWidth) {
    DecodedImage out;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (!dec || FAILED(dec->GetFrame(0, &frame))) return out;
    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    ComPtr<IWICBitmapSource> src = frame;
    if (targetWidth > 0 && w > targetWidth) {
        UINT th = std::max<UINT>(1, (UINT)((unsigned long long)h * targetWidth / w));
        ComPtr<IWICBitmapScaler> sc;
        if (SUCCEEDED(f->CreateBitmapScaler(&sc)) &&
            SUCCEEDED(sc->Initialize(src.Get(), targetWidth, th, WICBitmapInterpolationModeHighQualityCubic))) {
            src = sc;
            w = targetWidth;
            h = th;
        }
    }
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(f->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(src.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                WICBitmapPaletteTypeCustom)))
        return out;
    out.bgra.resize((size_t)w * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, (UINT)out.bgra.size(), out.bgra.data()))) {
        out.bgra.clear();
        return out;
    }
    out.width = w;
    out.height = h;
    // dominant colour: the average of the pixels, weighted by how colourful and bright they are (grey pixels count for
    // little)
    double sr = 0, sg = 0, sb = 0, sw = 0;
    for (size_t i = 0; i + 3 < out.bgra.size(); i += 4 * 7) {
        float b = out.bgra[i] / 255.0f, g = out.bgra[i + 1] / 255.0f, r = out.bgra[i + 2] / 255.0f;
        float mx = std::max({r, g, b}), mn = std::min({r, g, b});
        float wgt = (mx - mn) * (0.25f + mx) + 0.02f;
        sr += r * wgt;
        sg += g * wgt;
        sb += b * wgt;
        sw += wgt;
    }
    if (sw > 0) {
        out.accent[0] = (float)(sr / sw);
        out.accent[1] = (float)(sg / sw);
        out.accent[2] = (float)(sb / sw);
    }
    return out;
}

DecodedImage DecodeImageFile(const wchar_t* path, UINT targetWidth) {
    auto f = Factory();
    ComPtr<IWICBitmapDecoder> dec;
    if (!f || FAILED(f->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)))
        return {};
    return Convert(f.Get(), dec.Get(), targetWidth);
}

DecodedImage DecodeImageMemory(const void* data, size_t size, UINT targetWidth) {
    auto f = Factory();
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> dec;
    if (!f || FAILED(f->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory((WICInProcPointer)data, (DWORD)size)) ||
        FAILED(f->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &dec)))
        return {};
    return Convert(f.Get(), dec.Get(), targetWidth);
}

ComPtr<ID2D1Bitmap1> MakeBitmap(Gfx& gfx, const DecodedImage& img) {
    ComPtr<ID2D1Bitmap1> bmp;
    if (!img.ok() || !gfx.dc()) return bmp;
    gfx.dc()->CreateBitmap(
        D2D1::SizeU(img.width, img.height), img.bgra.data(), img.width * 4,
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,
                                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
        &bmp);
    return bmp;
}

}  // namespace cr
