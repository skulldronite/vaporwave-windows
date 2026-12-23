// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "gfx/BadCovers.h"
#include "gfx/CoverDiskCache.h"
#include "gfx/CoverMetrics.h"
#include "gfx/LagLog.h"
#include "library/TagReader.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <chrono>
#include <utility>

namespace cr {
namespace {
std::string CoverKey(const vw::Track& t) {
  if (t.album != "Unknown Album" && !t.albumKey.empty()) return "A|" + t.albumKey;
  return "T|" + t.path;
}
bool Keep(int px) {
  return px > 0 && std::cmp_less_equal(px, kCoverDiskMaxPx);
}
}  // namespace

void FillFileCover(ItemData& d, const std::string& path, int px, CoverUse use) {
  WIN32_FILE_ATTRIBUTE_DATA info{};
  std::wstring const wide = vw::Widen(path);
  bool const available = GetFileAttributesExW(wide.c_str(), GetFileExInfoStandard, &info) != 0;
  uint64_t const size = (uint64_t{info.nFileSizeHigh} << 32U) | info.nFileSizeLow;
  uint64_t const time =
      (uint64_t{info.ftLastWriteTime.dwHighDateTime} << 32U) | info.ftLastWriteTime.dwLowDateTime;
  std::string const signature = "F|" + path + "|" + std::to_string(size) + "|" +
                                std::to_string(time) + "|" + std::to_string(px);
  d.imageKey = signature;
  if (available && Keep(px)) CoverDiskClaim(CoverDiskDir(), signature, use, d.imageKey);
  auto const ticket = CoverDiskGeneration();
  d.imageLoader = [wide = wide, signature = signature, available = available, px = px,
                   ticket = ticket] {
    bool const kept = available && Keep(px);
    DecodedImage cached;
    if (kept && CoverDiskLoad(CoverDiskDir(), signature, cached)) {
      CountCover(CoverEvent::DiskHit, signature);
      return cached;
    }
    CountCover(CoverEvent::SourceRead, signature);
    CountCover(CoverEvent::Decode, signature);
    auto image = DecodeImageFile(wide.c_str(), static_cast<UINT>(px));
    if (kept && image.ok()) CoverDiskStore(CoverDiskDir(), signature, image, ticket);
    return image;
  };
}

void FillCover(ItemData& d, const vw::Track& t, int px, CoverUse use) {
  if (!t.cover.valid()) {
    d.imageKey.clear();
    d.imageLoader = nullptr;
    return;
  }
  if (!t.cover.externalPath.empty()) {
    FillFileCover(d, t.cover.externalPath, px, use);
    return;
  }
  d.imageKey = CoverKey(t) + "|" + std::to_string(t.mtime) + "|" + std::to_string(px);
  if (Keep(px))
    CoverDiskClaim(CoverDiskDir(),
                   CoverSignature(t.path, t.cover.offset, t.cover.size, t.mtime, px), use,
                   d.imageKey);
  auto const ticket = CoverDiskGeneration();
  d.imageLoader = [track = t, px, ticket]() -> DecodedImage {
    std::string const badSignature =
        CoverSignature(track.path, track.cover.offset, track.cover.size, track.mtime, 0);
    if (CoverKnownBad(badSignature)) return {};
    bool const kept = Keep(px);
    std::string const signature =
        CoverSignature(track.path, track.cover.offset, track.cover.size, track.mtime, px);
    DecodedImage cached;
    if (kept && CoverDiskLoad(CoverDiskDir(), signature, cached)) {
      CountCover(CoverEvent::DiskHit, signature);
      return cached;
    }
    auto const t0 = std::chrono::steady_clock::now();
    CountCover(CoverEvent::SourceRead, signature);
    std::vector<uint8_t> bytes = vw::ReadCoverBytes(track);
    if (lag::Enabled())
      lag::Note(
          "cover read: {} bytes in {:.1f} ms", bytes.size(),
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    if (bytes.empty()) return {};
    CountCover(CoverEvent::Decode, signature);
    DecodedImage img = DecodeImageMemory(bytes.data(), bytes.size(), static_cast<UINT>(px));
    if (!img.ok())
      CoverMarkBad(badSignature);
    else if (kept)
      CoverDiskStore(CoverDiskDir(), signature, img, ticket);
    return img;
  };
}
}  // namespace cr
