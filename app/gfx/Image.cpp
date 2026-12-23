// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/Image.h"

#include "gfx/Accent.h"
#include "gfx/LagLog.h"

#include <shlwapi.h>

#include <algorithm>
#include <chrono>
#include <limits>

namespace cr {

namespace {

// One factory for every decode: it is free-threaded and creating one costs more than a small cover
// takes to decode. It is deliberately never released (the process is ending when it would be).
ComPtr<IWICImagingFactory> Factory() {
  static IWICImagingFactory* const shared = [] {
    IWICImagingFactory* f = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&f))))
      return static_cast<IWICImagingFactory*>(nullptr);
    return f;
  }();
  return shared;
}

// No cover or picked photo needs more than this once decoded; a broken or hostile file that claims
// to is refused before the memory is asked for.
constexpr UINT kMaxDecodedBytes = 256u << 20U;

// A JPEG decoder can produce a picture 1/2, 1/4 or 1/8 the size directly (the inverse transform
// simply works on fewer coefficients), which skips most of a full-size decode. Returns the
// smallest such picture that is still at least `target` wide, or null when the codec cannot (PNG,
// ...) or the picture is already small. The caller scales the rest of the way.
ComPtr<IWICBitmapSource> DecodeReduced(IWICImagingFactory* f, IWICBitmapFrameDecode* frame, UINT w,
                                       UINT h, UINT target) {
  ComPtr<IWICBitmapSourceTransform> tr;
  if (FAILED(frame->QueryInterface(IID_PPV_ARGS(&tr)))) return nullptr;
  for (UINT const divisor : {8u, 4u, 2u}) {
    UINT rw = (w + divisor - 1) / divisor;
    UINT rh = (h + divisor - 1) / divisor;
    if (rw < target) continue;
    if (FAILED(tr->GetClosestSize(&rw, &rh)) || rw < target || rw >= w || rh == 0) continue;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppPBGRA;
    if (FAILED(tr->GetClosestPixelFormat(&format))) continue;
    ComPtr<IWICBitmap> bmp;
    if (FAILED(f->CreateBitmap(rw, rh, format, WICBitmapCacheOnLoad, &bmp))) return nullptr;
    ComPtr<IWICBitmapLock> lock;
    WICRect const all{
        .X = 0, .Y = 0, .Width = static_cast<INT>(rw), .Height = static_cast<INT>(rh)};
    UINT stride = 0, size = 0;
    BYTE* data = nullptr;
    if (FAILED(bmp->Lock(&all, WICBitmapLockWrite, &lock)) || FAILED(lock->GetStride(&stride)) ||
        FAILED(lock->GetDataPointer(&size, &data)))
      return nullptr;
    WICPixelFormatGUID got = format;
    HRESULT const hr =
        tr->CopyPixels(nullptr, rw, rh, &got, WICBitmapTransformRotate0, stride, size, data);
    if (FAILED(hr) || got != format) return nullptr;
    lock.Reset();
    return bmp;
  }
  return nullptr;
}

DecodedImage Convert(IWICImagingFactory* f, IWICBitmapDecoder* dec, UINT targetWidth) {
  DecodedImage out;
  auto const t0 = std::chrono::steady_clock::now();
  ComPtr<IWICBitmapFrameDecode> frame;
  if ((dec == nullptr) || FAILED(dec->GetFrame(0, &frame))) return out;
  UINT w = 0, h = 0;
  if (FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0) return out;
  UINT const srcW = w, srcH = h;
  ComPtr<IWICBitmapSource> src = frame;
  if (targetWidth > 0 && w > targetWidth) {
    ComPtr<IWICBitmapSource> const reduced = DecodeReduced(f, frame.Get(), w, h, targetWidth);
    if (reduced != nullptr && SUCCEEDED(reduced->GetSize(&w, &h))) src = reduced;
  }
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
  if (byteCount > kMaxDecodedBytes) return out;
  out.bgra.resize(byteCount);
  if (FAILED(conv->CopyPixels(nullptr, stride, byteCount, out.bgra.data()))) {
    out.bgra.clear();
    return out;
  }
  auto const t1 = std::chrono::steady_clock::now();
  out.width = w;
  out.height = h;
  // the picture's colour, for the controls and the glow
  ComputeAccent(out.bgra, out.accent, out.width);
  if (lag::Enabled()) {
    auto const ms = [](auto a, auto b) {
      return std::chrono::duration<double, std::milli>(b - a).count();
    };
    lag::Note("cover pixels: {}x{} -> {}x{}, decode+scale {:.1f} ms, accent {:.1f} ms", srcW, srcH,
              w, h, ms(t0, t1), ms(t1, std::chrono::steady_clock::now()));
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
