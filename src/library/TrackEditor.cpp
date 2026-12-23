// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/TrackEditor.h"

#include "library/AudioHash.h"
#include "library/TagReader.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <windows.h>
#include <bcrypt.h>
#include <fileref.h>
#include <tpropertymap.h>
#include <tvariant.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace vw {
namespace {
constexpr const char* keys[] = {"TITLE", "ARTIST", "ALBUM",       "ALBUMARTIST",
                                "GENRE", "DATE",   "TRACKNUMBER", "DISCNUMBER"};
struct Handle {
  Handle(Handle&&) = delete;
  Handle& operator=(Handle&&) = delete;
  HANDLE value = INVALID_HANDLE_VALUE;
  explicit Handle(HANDLE v) : value(v) {}
  ~Handle() {
    if (value != INVALID_HANDLE_VALUE) CloseHandle(value);
  }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
};
void Require(bool ok, const std::string& message) {
  if (!ok) throw std::runtime_error(message);
}
std::wstring Extension(const std::filesystem::path& path) {
  auto ext = path.extension().wstring();
  std::ranges::transform(ext, ext.begin(),
                         [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
  return ext;
}
EditStamp Stamp(HANDLE handle) {
  BY_HANDLE_FILE_INFORMATION info{};
  Require(GetFileInformationByHandle(handle, &info) != 0, Tr("Could not inspect the audio file."));
  Require((info.dwFileAttributes & (static_cast<DWORD>(FILE_ATTRIBUTE_DIRECTORY) |
                                    static_cast<DWORD>(FILE_ATTRIBUTE_REPARSE_POINT))) == 0,
          Tr("Links and directories cannot be edited."));
  return {.size = (uint64_t{info.nFileSizeHigh} << 32U) | info.nFileSizeLow,
          .modified = (uint64_t{info.ftLastWriteTime.dwHighDateTime} << 32U) |
                      info.ftLastWriteTime.dwLowDateTime,
          .identity = (uint64_t{info.nFileIndexHigh} << 32U) | info.nFileIndexLow,
          .volume = info.dwVolumeSerialNumber};
}
TagLib::String Text(const std::string& s) {
  return {s, TagLib::String::UTF8};
}
std::string Value(const TagLib::PropertyMap& map, size_t i) {
  auto const found = map.find(keys[i]);
  return found == map.end() || found->second.isEmpty() ? "" : found->second.front().to8Bit(true);
}
std::filesystem::path Scratch(const std::filesystem::path& source, const wchar_t* kind) {
  GUID id{};
  Require(SUCCEEDED(CoCreateGuid(&id)), Tr("Could not create a temporary file identity."));
  wchar_t guid[40]{};
  Require(StringFromGUID2(id, guid, 40) > 0, Tr("Could not format a temporary file identity."));
  return source.parent_path() /
         (L".vaporwave-" + std::wstring(kind) + guid + source.extension().wstring());
}
std::string SystemError(const std::string& action, DWORD code) {
  wchar_t message[512]{};
  FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                 message, 512, nullptr);
  return std::string(action) + " " + Narrow(message);
}
}  // namespace

bool EditorSupports(const std::filesystem::path& path) {
  auto const ext = Extension(path);
  return ext == L".mp3" || ext == L".flac" || ext == L".m4a" || ext == L".mp4" || ext == L".wav";
}
EditableTrack ReadEditableTrack(const std::filesystem::path& path) {
  Require(EditorSupports(path), Tr("Editing this audio format is not supported."));
  Handle const lock(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
  Require(lock.value != INVALID_HANDLE_VALUE,
          Tr("The file could not be read or is being changed by another application."));
  EditableTrack result;
  result.path = path;
  result.stamp = Stamp(lock.value);
  TagLib::FileRef const file(path.c_str(), false);
  Require(!file.isNull() && file.file()->isValid(),
          Tr("The file's metadata could not be read safely."));
  auto const properties = file.properties();
  for (size_t i = 0; i < kEditFieldCount; ++i) {
    result.values[i] = Value(properties, i);
    if (i >= 6) result.values[i] = result.values[i].substr(0, result.values[i].find('/'));
  }
  result.artwork = Extension(path) != L".wav";
  return result;
}
bool ValidateEdit(const TrackEdit& edit, std::string& error) {
  bool any = edit.picture.has_value();
  for (size_t i = 0; i < kEditFieldCount; ++i) {
    if (!edit.fields[i]) continue;
    any = true;
    auto const& value = *edit.fields[i];
    if (value.size() > 65536 || value.find('\0') != std::string::npos ||
        value.find_first_of("\r\n") != std::string::npos) {
      error = Tr("Fields must be single-line text of at most 65,536 bytes.");
      return false;
    }
    if (i >= 6 && !value.empty() &&
        (value.size() > 4 || value == "0" ||
         !std::ranges::all_of(value, [](char c) { return c >= '0' && c <= '9'; }) ||
         value.front() == '0')) {
      error = Tr("Track and disc numbers must be 1 to 9999, or blank to remove them.");
      return false;
    }
    if (i == 5 && !value.empty()) {
      bool ok = (value.size() == 4 || value.size() == 7 || value.size() == 10);
      for (size_t n = 0; n < value.size(); ++n)
        ok = ok && ((n == 4 || n == 7) ? value[n] == '-' : value[n] >= '0' && value[n] <= '9');
      if (ok) {
        int const y = std::stoi(value.substr(0, 4));
        int const m = value.size() >= 7 ? std::stoi(value.substr(5, 2)) : 1;
        int const d = value.size() == 10 ? std::stoi(value.substr(8, 2)) : 1;
        ok = y > 0 && std::chrono::year_month_day(std::chrono::year(y),
                                                  std::chrono::month(static_cast<unsigned>(m)),
                                                  std::chrono::day(static_cast<unsigned>(d)))
                          .ok();
      }
      if (!ok) {
        error = Tr("Use YYYY, YYYY-MM, or YYYY-MM-DD for the recording date.");
        return false;
      }
    }
  }
  if (edit.picture &&
      (edit.picture->empty() || edit.picture->size() > static_cast<size_t>(16 * 1024 * 1024))) {
    error = Tr("The artwork is empty or too large.");
    return false;
  }
  if (!any) {
    error = Tr("There are no changes to save.");
    return false;
  }
  error.clear();
  return true;
}

PreparedTrackEdit::~PreparedTrackEdit() {
  std::error_code ignored;
  if (!m_temp.empty()) std::filesystem::remove(m_temp, ignored);
  // Backups only exist after a successful replacement or a replacement error. Never
  // delete them from a failure path: the user may need them for recovery.
}
std::unique_ptr<PreparedTrackEdit> PrepareTrackEdit(const EditableTrack& original,
                                                    const TrackEdit& edit) {
  std::string error;
  bool const valid = ValidateEdit(edit, error);
  Require(valid, error);
  Require(EditorSupports(original.path), Tr("Unsupported file format."));
  bool const wav = Extension(original.path) == L".wav";
  Require(!wav || (!edit.picture && !edit.fields[3] && !edit.fields[7]),
          Tr("WAV does not support these editing controls."));
  Handle const lock(CreateFileW(original.path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
  Require(lock.value != INVALID_HANDLE_VALUE, Tr("The audio file is locked or unavailable."));
  Require(Stamp(lock.value) == original.stamp,
          Tr("The file changed outside Vaporwave. Close and reopen the editor before saving."));
  Require((GetFileAttributesW(original.path.c_str()) & FILE_ATTRIBUTE_READONLY) == 0,
          Tr("The audio file is read-only."));
  auto prepared = std::unique_ptr<PreparedTrackEdit>(new PreparedTrackEdit());
  prepared->m_source = original.path;
  prepared->m_expected = original.stamp;
  prepared->m_temp = Scratch(original.path, L"edit-");
  prepared->m_backup = Scratch(original.path, L"backup-");
  Require(CopyFileW(original.path.c_str(), prepared->m_temp.c_str(), TRUE) != 0,
          Tr("Could not create a working copy beside the audio file. Check free space and folder "
             "permissions."));
  auto const audio = AudioHash(original.path);
  TagLib::PropertyMap expected;
  TagLib::List<TagLib::VariantMap> pictures;
  {
    TagLib::FileRef file(prepared->m_temp.c_str(), false);
    Require(!file.isNull() && file.file()->isValid(), Tr("Could not open the working copy."));
    expected = file.properties();
    for (size_t i = 0; i < kEditFieldCount; ++i) {
      if (!edit.fields[i]) continue;
      auto value = edit.fields[i].value_or(std::string{});
      if (i >= 6 && !value.empty()) {
        auto const old = Value(expected, i);
        auto const slash = old.find('/');
        if (slash != std::string::npos) value += old.substr(slash);
      }
      expected.erase(keys[i]);
      if (!value.empty()) expected.insert(keys[i], TagLib::StringList(Text(value)));
    }
    Require(file.setProperties(expected).isEmpty(),
            Tr("The file cannot represent one or more edited fields."));
    if (wav && edit.fields[6]) {
      // The standard INFO position is IPRT. Remove its legacy alias only when
      // changing the number, so it cannot resurrect a cleared position.
      file.removeUnsupportedProperties(TagLib::StringList("ITRK"));
    }
    pictures = file.complexProperties("PICTURE");
    if (edit.picture) {
      TagLib::VariantMap picture;
      picture.insert("data", TagLib::ByteVector(reinterpret_cast<const char*>(edit.picture->data()),
                                                static_cast<unsigned>(edit.picture->size())));
      picture.insert("mimeType", TagLib::String("image/png"));
      picture.insert("pictureType", TagLib::String("Front Cover"));
      picture.insert("description", TagLib::String());
      // Keep back covers and other embedded images. Untyped MP4 covers use the
      // first picture as their front cover; ID3/FLAC identify it explicitly.
      TagLib::List<TagLib::VariantMap> replacement;
      replacement.append(picture);
      bool skippedUntyped = false;
      for (auto const& old : pictures) {
        auto const type = old.value("pictureType").toString();
        if (type == "Front Cover") continue;
        if (type.isEmpty() && !skippedUntyped) {
          skippedUntyped = true;
          continue;
        }
        replacement.append(old);
      }
      pictures = replacement;
      Require(file.setComplexProperties("PICTURE", pictures),
              Tr("This file cannot store the replacement artwork."));
    }
    Require(file.save(), Tr("Could not save the working copy."));
  }
  {
    TagLib::FileRef const verify(prepared->m_temp.c_str(), false);
    Require(!verify.isNull() && verify.file()->isValid(),
            Tr("The saved metadata failed validation."));
    auto const actual = verify.properties();
    for (auto const& it : expected)
      Require(actual.contains(it.first) && actual[it.first] == it.second,
              Tr("Metadata preservation check failed. The original has not been changed."));
    for (size_t i = 0; i < kEditFieldCount; ++i)
      if (auto const& field = edit.fields[i]; field && field->empty())
        Require(!actual.contains(keys[i]), Tr("A cleared field did not save correctly."));
    auto const savedPictures = verify.complexProperties("PICTURE");
    Require(savedPictures.size() == pictures.size(), Tr("Artwork preservation check failed."));
    for (unsigned i = 0; i < pictures.size(); ++i)
      Require(savedPictures[i]["data"].toByteVector() == pictures[i]["data"].toByteVector(),
              Tr("Artwork verification failed."));
  }
  Require(AudioHash(prepared->m_temp) == audio,
          Tr("Audio preservation check failed. The original has not been changed."));
  Handle const output(CreateFileW(prepared->m_temp.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
  Require(output.value != INVALID_HANDLE_VALUE && (FlushFileBuffers(output.value) != 0),
          Tr("Could not flush the replacement file to disk."));
  return prepared;
}
bool PreparedTrackEdit::commit(std::string& error) {
  try {
    {
      Handle const lock(CreateFileW(m_source.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
      Require(lock.value != INVALID_HANDLE_VALUE,
              Tr("The audio file is locked by another application."));
      Require(Stamp(lock.value) == m_expected,
              Tr("The original changed while saving. Reopen the editor before trying again."));
    }
    if (ReplaceFileW(m_source.c_str(), m_temp.c_str(), m_backup.c_str(), 0, nullptr, nullptr) ==
        0) {
      DWORD const code = GetLastError();
      error = SystemError(Tr("Windows could not replace the audio file."), code);
      if (std::filesystem::exists(m_backup))
        error += " " + Fmt("Recovery copy: {}", PathToUtf8(m_backup));
      return false;
    }
    m_temp.clear();
    std::error_code ignored;
    std::filesystem::remove(m_backup, ignored);
    error.clear();
    return true;
  } catch (const std::exception& e) {
    error = e.what();
    return false;
  }
}
}  // namespace vw
