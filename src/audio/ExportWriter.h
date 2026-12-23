// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/ExportAudio.h"

#include <memory>

namespace vw::export_detail {
class Writer {
 public:
  Writer(Writer&&) = delete;
  Writer& operator=(Writer&&) = delete;
  Writer(const ExportOptions& options, const std::filesystem::path& temporary);
  ~Writer();
  Writer(const Writer&) = delete;
  Writer& operator=(const Writer&) = delete;
  void write(std::span<const float> stereo, float gain = 1);
  void finish();
  [[nodiscard]] uint64_t clipped() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> m;
};
void CopyTags(const ExportOptions& options, const std::filesystem::path& temporary);
ExportResult EncodeCopy(const ExportOptions& options, const std::filesystem::path& temporary,
                        ExportProgress& progress);
}  // namespace vw::export_detail
