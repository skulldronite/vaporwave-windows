// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/ExportAudio.h"

#include "audio/ExportNaming.h"
#include "audio/ExportWriter.h"
#include "util/FileStamp.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <stdexcept>

namespace vw {
namespace {
struct Temporary {
  explicit Temporary(std::filesystem::path file) : path(std::move(file)) {}
  Temporary(const Temporary&) = delete;
  Temporary& operator=(const Temporary&) = delete;
  Temporary(Temporary&&) = delete;
  Temporary& operator=(Temporary&&) = delete;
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
  if (StringFromGUID2(id, text, 40) == 0)
    throw std::runtime_error(Tr("Could not name the export."));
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
ExportResult SaveAudioCopy(const ExportOptions& options, ExportProgress& progress) {
  if (!CanExportAudio(options.source))
    throw std::runtime_error(Tr("This format cannot be exported."));
  auto const source = PathFromUtf8(options.source.path);
  if (options.destination.empty() || !options.destination.is_absolute() ||
      std::filesystem::exists(options.destination))
    throw std::runtime_error(Tr("Choose a new filename. Existing files are never overwritten."));
  auto const ext = options.destination.extension().wstring();
  const auto* const expected = ExportExtension(options.format);
  if (_wcsicmp(ext.c_str(), expected) != 0)
    throw std::runtime_error(Tr("The filename extension must match the selected format."));
  FileStamp const before = FileStamp::Of(source);
  Temporary const temporary(Reserve(options.destination));
  auto result = export_detail::EncodeCopy(options, temporary.path, progress);
  if (result.cancelled) return result;
  export_detail::CopyTags(options, temporary.path);
  if (progress.cancel.load()) {
    result.cancelled = true;
    return result;
  }
  if (FileStamp::Of(source) != before)
    throw std::runtime_error(Tr("The source changed during export. Please try again."));
  // No REPLACE_EXISTING: even a file created after the save dialog is protected.
  if (MoveFileExW(temporary.path.c_str(), options.destination.c_str(), MOVEFILE_WRITE_THROUGH) == 0)
    throw std::runtime_error(
        Tr("Could not finish saving. Check the folder and choose a new filename."));
  result.path = options.destination;
  progress.fraction.store(1);
  return result;
}
}  // namespace vw
