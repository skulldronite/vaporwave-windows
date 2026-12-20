#pragma once
#include "audio/ExportAudio.h"
namespace vw {
bool HasExportEdits(const ExportOptions& options);
std::string ExportTitle(const ExportOptions& options);
std::wstring ExportFilename(const ExportOptions& options);
}  // namespace vw
