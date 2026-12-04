#include "gfx/Image.h"

#include <shlwapi.h>

#include <algorithm>
#include <limits>

namespace cr {

namespace {

// An eight-bit channel is exactly representable as float before normalization.
constexpr float ChannelFraction(uint8_t channel) {
  return static_cast<float>(channel) / 255.0f;
}

ComPtr<IWICImagingFactory> Factory() {
  ComPtr<IWICImagingFactory> f;
  CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
  return f;
}

DecodedImage Convert(IWICImagingFactory* f, IWICBitmapDecoder* dec, UINT targetWidth) {
  DecodedImage out;
  ComPtr<IWICBitmapFrameDecode> frame;
  if ((dec == nullptr) || FAILED(dec->GetFrame(0, &frame))) return out;
  UINT w = 0, h = 0;
  if (FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0) return out;
  ComPtr<IWICBitmapSource> src = frame;
  if (targetWidth > 0 && w > targetWidth) {
    UINT const th =
        std::max<UINT>(1, static_cast<UINT>(static_cast<unsigned long long>(h) * targetWidth / w));
    ComPtr<IWICBitmapScaler> sc;
    if (SUCCEEDED(f->CreateBitmapScaler(&sc)) &&
        SUCCEEDED(sc->Initialize(src.Get(), targetWidth, th,
                                 WICBitmapInterpolationModeHighQualityCubic))) {
      src = sc;
      w = targetWidth;
      h = th;
    }
  }
  ComPtr<IWICFormatConverter> conv;
  if (FAILED(f->CreateFormatConverter(&conv)) ||
      FAILED(conv->Initialize(src.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                              nullptr, 0.0, WICBitmapPaletteTypeCustom)))
    return out;
  // WIC accepts a UINT byte count and stride. Reject oversized images before either can overflow.
  if (w > std::numeric_limits<UINT>::max() / 4) return out;
  const UINT stride = w * 4;
  if (h > std::numeric_limits<UINT>::max() / stride) return out;
  const UINT byteCount = stride * h;
  out.bgra.resize(byteCount);
  if (FAILED(conv->CopyPixels(nullptr, stride, byteCount, out.bgra.data()))) {
    out.bgra.clear();
    return out;
  }
  out.width = w;
  out.height = h;
  // dominant colour: the average of the pixels, weighted by how colourful and bright they are (grey
  // pixels count for little)
  double sr = 0, sg = 0, sb = 0, sw = 0;
  for (size_t i = 0; i + 3 < out.bgra.size(); i += size_t{4} * 7) {
    const float b = ChannelFraction(out.bgra[i]), g = ChannelFraction(out.bgra[i + 1]),
                r = ChannelFraction(out.bgra[i + 2]);
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b});
    float const wgt = (mx - mn) * (0.25f + mx) + 0.02f;
    sr += r * wgt;
    sg += g * wgt;
    sb += b * wgt;
    sw += wgt;
  }
  if (sw > 0) {
    out.accent[0] = static_cast<float>(sr / sw);
    out.accent[1] = static_cast<float>(sg / sw);
    out.accent[2] = static_cast<float>(sb / sw);
  }
  return out;
}

}  // namespace

DecodedImage DecodeImageFile(const wchar_t* path, UINT targetWidth) {
  auto const f = Factory();
  ComPtr<IWICBitmapDecoder> dec;
  if ((f == nullptr) || FAILED(f->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                                                            WICDecodeMetadataCacheOnDemand, &dec)))
    return {};
  return Convert(f.Get(), dec.Get(), targetWidth);
}

DecodedImage DecodeImageMemory(const void* data, size_t size, UINT targetWidth) {
  if (data == nullptr || size == 0 || size > std::numeric_limits<UINT>::max()) return {};
  auto const f = Factory();
  ComPtr<IStream> stream;
  stream.Attach(SHCreateMemStream(static_cast<const BYTE*>(data), static_cast<UINT>(size)));
  ComPtr<IWICBitmapDecoder> dec;
  if (f == nullptr || stream == nullptr ||
      FAILED(
          f->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &dec)))
    return {};
  return Convert(f.Get(), dec.Get(), targetWidth);
}

ComPtr<ID2D1Bitmap1> MakeBitmap(Gfx const& gfx, const DecodedImage& img) {
  ComPtr<ID2D1Bitmap1> bmp;
  if (!img.ok() || (gfx.dc() == nullptr)) return bmp;
  gfx.dc()->CreateBitmap(D2D1::SizeU(img.width, img.height), img.bgra.data(), img.width * 4,
                         D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,
                                                 D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                                   D2D1_ALPHA_MODE_PREMULTIPLIED)),
                         &bmp);
  return bmp;
}

}  // namespace cr
