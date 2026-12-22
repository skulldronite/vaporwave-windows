// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/ExportAudio.h"

#include "audio/ExportWriter.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <windows.h>

#include <algorithm>
#include <stdexcept>

namespace vw {
namespace {
struct Temporary {
  std::filesystem::path path;
  ~Temporary() {
    std::error_code ec;
    std::filesystem::remove(path, ec);
  }
};
std::filesystem::path Reserve(const std::filesystem::path& destination) {
  GUID id{};
  if (FAILED(CoCreateGuid(&id)))
    throw std::runtime_error(Tr("Could not create an export identity."));
  wchar_t text[40]{};
  if (!StringFromGUID2(id, text, 40)) throw std::runtime_error(Tr("Could not name the export."));
  auto path = destination.parent_path() /
              (std::wstring(L".vaporwave-export-") + text + destination.extension().wstring());
  HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                         nullptr);
  if (h == INVALID_HANDLE_VALUE)
    throw std::runtime_error(Tr("Could not create a file in the destination folder."));
  CloseHandle(h);
  return path;
}
}  // namespace
ExportResult SaveAudioCopy(const ExportOptions& o, ExportProgress& progress) {
  if (!CanExportAudio(o.source)) throw std::runtime_error(Tr("This format cannot be exported."));
  auto const source = PathFromUtf8(o.source.path);
  if (o.destination.empty() || !o.destination.is_absolute() ||
      std::filesystem::exists(o.destination))
    throw std::runtime_error(Tr("Choose a new filename. Existing files are never overwritten."));
  auto const ext = o.destination.extension().wstring();
  auto const expected = o.format == ExportFormat::Mp3    ? L".mp3"
                        : o.format == ExportFormat::Flac ? L".flac"
                                                         : L".wav";
  if (_wcsicmp(ext.c_str(), expected) != 0)
    throw std::runtime_error(Tr("The filename extension must match the selected format."));
  auto const modified = std::filesystem::last_write_time(source);
  auto const size = std::filesystem::file_size(source);
  Temporary temporary{Reserve(o.destination)};
  auto result = export_detail::EncodeCopy(o, temporary.path, progress);
  if (result.cancelled) return result;
  export_detail::CopyTags(o, temporary.path);
  if (progress.cancel.load()) {
    result.cancelled = true;
    return result;
  }
  if (std::filesystem::last_write_time(source) != modified ||
      std::filesystem::file_size(source) != size)
    throw std::runtime_error(Tr("The source changed during export. Please try again."));
  // No REPLACE_EXISTING: even a file created after the save dialog is protected.
  if (!MoveFileExW(temporary.path.c_str(), o.destination.c_str(), MOVEFILE_WRITE_THROUGH))
    throw std::runtime_error(
        Tr("Could not finish saving. Check the folder and choose a new filename."));
  result.path = o.destination;
  progress.fraction.store(1);
  return result;
}
}  // namespace vw
