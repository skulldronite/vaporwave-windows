// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ArtImage.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace cr {
bool SaveSquarePng(const DecodedImage& img, float sx, float sy, float side,
                   const std::filesystem::path& out) {
  if (!img.ok() || img.width > static_cast<UINT>(std::numeric_limits<INT>::max()) ||
      img.height > static_cast<UINT>(std::numeric_limits<INT>::max()) || !std::isfinite(sx) ||
      !std::isfinite(sy) || !std::isfinite(side) || side <= 0)
    return false;
  const size_t stride = size_t{img.width} * 4;
  if (stride > std::numeric_limits<UINT>::max() || img.bgra.size() / stride < img.height)
    return false;
  ComPtr<IWICImagingFactory> factory;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&factory))))
    return false;
  ComPtr<IWICBitmap> source;
  if (FAILED(factory->CreateBitmap(img.width, img.height, GUID_WICPixelFormat32bppPBGRA,
                                   WICBitmapCacheOnLoad, &source)))
    return false;
  const WICRect full{
      .X = 0, .Y = 0, .Width = static_cast<INT>(img.width), .Height = static_cast<INT>(img.height)};
  {
    ComPtr<IWICBitmapLock> lock;
    if (FAILED(source->Lock(&full, WICBitmapLockWrite, &lock))) return false;
    UINT targetStride = 0, bytes = 0;
    BYTE* pixels = nullptr;
    if (FAILED(lock->GetStride(&targetStride)) || FAILED(lock->GetDataPointer(&bytes, &pixels)) ||
        pixels == nullptr || targetStride < stride || size_t{bytes} / targetStride < img.height)
      return false;
    for (size_t row = 0; row < img.height; ++row)
      std::memcpy(pixels + row * targetStride, img.bgra.data() + row * stride, stride);
  }
  // Clamp in double precision before converting to WIC's signed pixel coordinates.
  const INT x =
      static_cast<INT>(std::round(std::clamp(double{sx}, 0.0, static_cast<double>(img.width - 1))));
  const INT y = static_cast<INT>(
      std::round(std::clamp(double{sy}, 0.0, static_cast<double>(img.height - 1))));
  const INT extent = static_cast<INT>(std::round(std::clamp(
      double{side}, 1.0, static_cast<double>(std::min(full.Width - x, full.Height - y)))));
  WICRect const crop{.X = x, .Y = y, .Width = extent, .Height = extent};
  ComPtr<IWICBitmapClipper> clip;
  if (FAILED(factory->CreateBitmapClipper(&clip)) || FAILED(clip->Initialize(source.Get(), &crop)))
    return false;
  ComPtr<IWICBitmapScaler> scaler;
  if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
      FAILED(scaler->Initialize(clip.Get(), 512, 512, WICBitmapInterpolationModeHighQualityCubic)))
    return false;
  ComPtr<IWICFormatConverter> converter;
  if (FAILED(factory->CreateFormatConverter(&converter)) ||
      FAILED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppBGRA,
                                   WICBitmapDitherTypeNone, nullptr, 0,
                                   WICBitmapPaletteTypeCustom)))
    return false;
  ComPtr<IWICStream> stream;
  if (FAILED(factory->CreateStream(&stream)) ||
      FAILED(stream->InitializeFromFilename(out.c_str(), GENERIC_WRITE)))
    return false;
  ComPtr<IWICBitmapEncoder> encoder;
  if (FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
      FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)))
    return false;
  ComPtr<IWICBitmapFrameEncode> frame;
  ComPtr<IPropertyBag2> bag;
  if (FAILED(encoder->CreateNewFrame(&frame, &bag)) || FAILED(frame->Initialize(bag.Get())) ||
      FAILED(frame->SetSize(512, 512)))
    return false;
  WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
  if (FAILED(frame->SetPixelFormat(&format)) || format != GUID_WICPixelFormat32bppBGRA ||
      FAILED(frame->WriteSource(converter.Get(), nullptr)))
    return false;
  return SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
}
}  // namespace cr
