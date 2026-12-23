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
std::string_view Variant(const ExportOptions& o, bool title) {
  if (!Effects(o)) return {};
  auto v = o.variant;
  if (v == ExportVariant::Automatic) {
    v = ExportVariant::Custom;
    if (o.speed > 1 && o.pitch > 1) v = ExportVariant::SpedUp;
    if (o.speed < 1 && o.pitch < 1) v = ExportVariant::Slowed;
  }
  if (v == ExportVariant::Slowed) return "Slowed";
  if (v == ExportVariant::SpedUp) return title ? "Sped-up" : "Sped Up";
  return "Custom";
}
}  // namespace
bool HasExportEdits(const ExportOptions& options) {
  return Effects(options) || options.start > .0005 ||
         options.end < options.source.durationSec - .0005;
}
std::string ExportTitle(const ExportOptions& options) {
  if (options.title) return *options.title;
  std::string const suffix(Variant(options, true));
  return options.source.title + (suffix.empty() ? "" : " (" + suffix + ")");
}
const wchar_t* ExportExtension(ExportFormat format) {
  if (format == ExportFormat::Mp3) return L".mp3";
  if (format == ExportFormat::Flac) return L".flac";
  return L".wav";
}
std::wstring ExportFilename(const ExportOptions& options) {
  std::string suffix(Variant(options, false));
  if (suffix.empty() && HasExportEdits(options)) suffix = "Trimmed";
  auto stem = Widen(options.source.title.empty() ? "Audio" : options.source.title);
  for (auto& c : stem)
    if (c < 32 || std::wstring_view(L"<>:\"/\\|?*").find(c) != std::wstring_view::npos) c = L'_';
  while (!stem.empty() && (stem.back() == L'.' || stem.back() == L' '))
    stem.pop_back();
  if (stem.empty()) stem = L"Audio";
  const auto* ext = ExportExtension(options.format);
  return stem + (suffix.empty() ? L"" : L" - " + Widen(suffix)) + ext;
}
}  // namespace vw
