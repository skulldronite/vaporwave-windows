// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace vw {
enum class EditField : uint8_t {
  Title,
  Artist,
  Album,
  AlbumArtist,
  Genre,
  Date,
  Track,
  Disc,
  Count
};
constexpr size_t kEditFieldCount = static_cast<size_t>(EditField::Count);
using EditValues = std::array<std::string, kEditFieldCount>;
struct EditStamp {
  uint64_t size = 0, modified = 0, identity = 0;
  uint32_t volume = 0;
  bool operator==(const EditStamp&) const = default;
};
struct EditableTrack {
  std::filesystem::path path;
  EditValues values;
  EditStamp stamp;
  bool artwork = false;
};
struct TrackEdit {
  std::array<std::optional<std::string>, kEditFieldCount> fields;
  std::optional<std::vector<uint8_t>> picture;  // Replacement PNG, absent means preserve.
};
// No display fallbacks: absent tags stay blank; a read failure is an error.
EditableTrack ReadEditableTrack(const std::filesystem::path& path);
bool EditorSupports(const std::filesystem::path& path);
bool ValidateEdit(const TrackEdit& edit, std::string& error);

// Prepared edits own their same-directory scratch file until committed. Destroying one
// cancels it without touching the source. Neither operation calls UI or playback code.
class PreparedTrackEdit {
 public:
  PreparedTrackEdit(PreparedTrackEdit&&) = delete;
  PreparedTrackEdit& operator=(PreparedTrackEdit&&) = delete;
  ~PreparedTrackEdit();
  PreparedTrackEdit(const PreparedTrackEdit&) = delete;
  PreparedTrackEdit& operator=(const PreparedTrackEdit&) = delete;
  bool commit(std::string& error);

 private:
  PreparedTrackEdit() = default;
  friend std::unique_ptr<PreparedTrackEdit> PrepareTrackEdit(const EditableTrack&,
                                                             const TrackEdit&);
  std::filesystem::path m_source, m_temp, m_backup;
  EditStamp m_expected;
};
std::unique_ptr<PreparedTrackEdit> PrepareTrackEdit(const EditableTrack& original,
                                                    const TrackEdit& edit);
}  // namespace vw
