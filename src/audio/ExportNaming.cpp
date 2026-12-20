// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/ExportNaming.h"

#include "util/Text.h"

#include <cmath>

namespace vw {
namespace {
bool Effects(const ExportOptions& o) {
  return std::abs(o.speed - 1) > .001f || std::abs(o.pitch - 1) > .001f;
}
std::string Variant(const ExportOptions& o, bool title) {
  if (!Effects(o)) return {};
  auto v = o.variant;
  if (v == ExportVariant::Automatic)
    v = o.speed > 1 && o.pitch > 1   ? ExportVariant::SpedUp
        : o.speed < 1 && o.pitch < 1 ? ExportVariant::Slowed
                                     : ExportVariant::Custom;
  return v == ExportVariant::Slowed   ? "Slowed"
         : v == ExportVariant::SpedUp ? (title ? "Sped-up" : "Sped Up")
                                      : "Custom";
}
}  // namespace
bool HasExportEdits(const ExportOptions& o) {
  return Effects(o) || o.start > .0005 || o.end < o.source.durationSec - .0005;
}
std::string ExportTitle(const ExportOptions& o) {
  if (o.title) return *o.title;
  auto suffix = Variant(o, true);
  return o.source.title + (suffix.empty() ? "" : " (" + suffix + ")");
}
std::wstring ExportFilename(const ExportOptions& o) {
  auto suffix = Variant(o, false);
  if (suffix.empty() && HasExportEdits(o)) suffix = "Trimmed";
  auto stem = Widen(o.source.title.empty() ? "Audio" : o.source.title);
  for (auto& c : stem)
    if (c < 32 || std::wstring_view(L"<>:\"/\\|?*").find(c) != std::wstring_view::npos) c = L'_';
  while (!stem.empty() && (stem.back() == L'.' || stem.back() == L' '))
    stem.pop_back();
  if (stem.empty()) stem = L"Audio";
  auto ext = o.format == ExportFormat::Mp3    ? L".mp3"
             : o.format == ExportFormat::Flac ? L".flac"
                                              : L".wav";
  return stem + (suffix.empty() ? L"" : L" - " + Widen(suffix)) + ext;
}
}  // namespace vw
