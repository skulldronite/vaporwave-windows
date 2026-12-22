// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/TrackEditor.h"
#include "library/TagReader.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <fileref.h>
#include <tpropertymap.h>
#include <tvariant.h>
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace vw {
namespace {
constexpr const char* keys[] = {"TITLE", "ARTIST", "ALBUM",       "ALBUMARTIST",
                                "GENRE", "DATE",   "TRACKNUMBER", "DISCNUMBER"};
struct Handle {
  HANDLE value = INVALID_HANDLE_VALUE;
  explicit Handle(HANDLE v) : value(v) {}
  ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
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
  Require((info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0,
          Tr("Links and directories cannot be edited."));
  return {.size = (uint64_t{info.nFileSizeHigh} << 32) | info.nFileSizeLow,
          .modified = (uint64_t{info.ftLastWriteTime.dwHighDateTime} << 32) |
                      info.ftLastWriteTime.dwLowDateTime,
          .identity = (uint64_t{info.nFileIndexHigh} << 32) | info.nFileIndexLow,
          .volume = info.dwVolumeSerialNumber};
}
TagLib::String Text(const std::string& s) { return TagLib::String(s, TagLib::String::UTF8); }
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

// Independently verify audio payload bytes, ignoring metadata containers. Hashing is
// streamed, including for multi-gigabyte lossless files. Reject layouts we cannot verify.
class Payload {
 public:
  explicit Payload(const std::filesystem::path& path) : in(path, std::ios::binary) {
    Require(in.good(), Tr("Could not read audio for verification."));
    in.seekg(0, std::ios::end);
    size = static_cast<uint64_t>(in.tellg());
    Require(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0,
            Tr("Could not initialise audio verification."));
    if (BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) < 0) {
      BCryptCloseAlgorithmProvider(algorithm, 0);
      algorithm = nullptr;
      throw std::runtime_error(Tr("Could not initialise audio verification."));
    }
  }
  ~Payload() {
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
  }
  Payload(const Payload&) = delete;
  Payload& operator=(const Payload&) = delete;
  std::vector<uint8_t> read(uint64_t at, size_t count) {
    Require(at <= size && count <= size - at, Tr("Malformed audio container."));
    in.clear(); in.seekg(static_cast<std::streamoff>(at));
    std::vector<uint8_t> result(count);
    in.read(reinterpret_cast<char*>(result.data()), static_cast<std::streamsize>(count));
    Require(in.good(), Tr("Could not read the complete audio container."));
    return result;
  }
  void add(uint64_t at, uint64_t length) {
    Require(length != 0 && at <= size && length <= size - at, Tr("Invalid audio payload."));
    while (length) {
      auto const count = static_cast<size_t>(std::min<uint64_t>(length, 1024 * 1024));
      auto bytes = read(at, count);
      Require(BCryptHashData(hash, bytes.data(), static_cast<ULONG>(count), 0) >= 0,
              Tr("Audio verification failed."));
      at += count; length -= count; total += count;
    }
  }
  std::array<uint8_t, 32> finish() {
    Require(total > 0, Tr("This file has no verifiable audio payload."));
    std::array<uint8_t, 32> result{};
    Require(BCryptFinishHash(hash, result.data(), static_cast<ULONG>(result.size()), 0) >= 0,
            Tr("Audio verification failed."));
    return result;
  }
  uint64_t size = 0, total = 0;
 private:
  std::ifstream in;
  BCRYPT_ALG_HANDLE algorithm = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
};
uint64_t Integer(const std::vector<uint8_t>& b, size_t offset, size_t n, bool little = false) {
  uint64_t result = 0;
  for (size_t i = 0; i < n; ++i) result = (result << 8) | b[offset + (little ? n - i - 1 : i)];
  return result;
}
bool Is(const std::vector<uint8_t>& bytes, size_t at, const char* text, size_t n = 4) {
  return bytes.size() >= at + n &&
         std::equal(text, text + n, bytes.begin() + static_cast<ptrdiff_t>(at));
}
std::pair<std::array<uint8_t, 32>, uint64_t> AudioHash(const std::filesystem::path& path) {
  Payload p(path);
  auto const ext = Extension(path);
  uint64_t start = 0;
  if (ext == L".mp3" || ext == L".flac") {
    auto head = p.read(0, 10);
    if (Is(head, 0, "ID3", 3)) {
      Require(head[3] >= 2 && head[3] <= 4, Tr("Unsupported ID3 version."));
      start = 10;
      for (size_t i = 6; i < 10; ++i) { Require(head[i] < 128, Tr("Invalid ID3 size.")); }
      start += (uint64_t{head[6]} << 21) | (uint64_t{head[7]} << 14) | (uint64_t{head[8]} << 7) |
               head[9];
      if (head[3] == 4 && (head[5] & 16)) start += 10;
    }
    if (ext == L".flac") {
      Require(Is(p.read(start, 4), 0, "fLaC"), Tr("Invalid FLAC header.")); start += 4;
      bool last = false;
      while (!last) {
        auto block = p.read(start, 4); last = (block[0] & 128) != 0;
        start += 4 + Integer(block, 1, 3);
        Require(start <= p.size, Tr("Invalid FLAC metadata block."));
      }
      p.add(start, p.size - start);
    } else {
      uint64_t end = p.size;
      if (end >= 128 && Is(p.read(end - 128, 3), 0, "TAG", 3)) end -= 128;
      if (end >= 32) {
        auto footer = p.read(end - 32, 32);
        if (Is(footer, 0, "APETAGEX", 8)) {
          auto length = Integer(footer, 12, 4, true);
          Require(length >= 32 && length <= end, Tr("Invalid APE tag.")); end -= length;
          if (end >= 32 && Is(p.read(end - 32, 8), 0, "APETAGEX", 8)) end -= 32;
        }
      }
      Require(start < end, Tr("Invalid MP3 audio extent.")); p.add(start, end - start);
    }
  } else if (ext == L".wav") {
    auto header = p.read(0, 12);
    Require(Is(header, 0, "RIFF") && Is(header, 8, "WAVE"),
            Tr("Only standard RIFF WAV files can be edited."));
    Require(Integer(header, 4, 4, true) + 8 == p.size, Tr("Incomplete or nonstandard WAV file."));
    uint64_t at = 12;
    while (at < p.size) {
      auto chunk = p.read(at, 8); auto length = Integer(chunk, 4, 4, true);
      Require(length <= p.size - at - 8, Tr("Invalid WAV chunk."));
      if (Is(chunk, 0, "data")) p.add(at + 8, length);
      at += 8 + length + (length & 1);
      Require(at <= p.size, Tr("Invalid WAV padding."));
    }
  } else {
    uint64_t at = 0; int movies = 0;
    while (at < p.size) {
      auto box = p.read(at, 8); auto length = Integer(box, 0, 4); uint64_t header = 8;
      if (length == 1) { length = Integer(p.read(at + 8, 8), 0, 8); header = 16; }
      else if (length == 0) length = p.size - at;
      Require(length >= header && length <= p.size - at, Tr("Invalid MP4 box."));
      Require(!Is(box, 4, "moof"), Tr("Fragmented MP4 editing is not supported."));
      if (Is(box, 4, "moov")) ++movies;
      if (Is(box, 4, "mdat")) p.add(at + header, length - header);
      at += length;
    }
    Require(movies == 1, Tr("Unsupported MP4 movie layout."));
  }
  return {p.finish(), p.total};
}
}

bool EditorSupports(const std::filesystem::path& path) {
  auto const ext = Extension(path);
  return ext == L".mp3" || ext == L".flac" || ext == L".m4a" || ext == L".mp4" || ext == L".wav";
}
EditableTrack ReadEditableTrack(const std::filesystem::path& path) {
  Require(EditorSupports(path), Tr("Editing this audio format is not supported."));
  Handle lock(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                          FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
  Require(lock.value != INVALID_HANDLE_VALUE,
          Tr("The file could not be read or is being changed by another application."));
  EditableTrack result; result.path = path; result.stamp = Stamp(lock.value);
  TagLib::FileRef file(path.c_str(), false);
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
    any = true; auto const& value = *edit.fields[i];
    if (value.size() > 65536 || value.find('\0') != std::string::npos ||
        value.find_first_of("\r\n") != std::string::npos) {
      error = Tr("Fields must be single-line text of at most 65,536 bytes."); return false;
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
        int y = std::stoi(value.substr(0, 4));
        int m = value.size() >= 7 ? std::stoi(value.substr(5, 2)) : 1;
        int d = value.size() == 10 ? std::stoi(value.substr(8, 2)) : 1;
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
  if (edit.picture && (edit.picture->empty() || edit.picture->size() > 16 * 1024 * 1024)) {
    error = Tr("The artwork is empty or too large.");
    return false;
  }
  if (!any) { error = Tr("There are no changes to save."); return false; }
  error.clear(); return true;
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
  Require(valid, error.c_str());
  Require(EditorSupports(original.path), Tr("Unsupported file format."));
  bool const wav = Extension(original.path) == L".wav";
  Require(!wav || (!edit.picture && !edit.fields[3] && !edit.fields[7]),
          Tr("WAV does not support these editing controls."));
  Handle lock(CreateFileW(original.path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                          OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
  Require(lock.value != INVALID_HANDLE_VALUE, Tr("The audio file is locked or unavailable."));
  Require(Stamp(lock.value) == original.stamp,
          Tr("The file changed outside Vaporwave. Close and reopen the editor before saving."));
  Require((GetFileAttributesW(original.path.c_str()) & FILE_ATTRIBUTE_READONLY) == 0,
          Tr("The audio file is read-only."));
  auto prepared = std::unique_ptr<PreparedTrackEdit>(new PreparedTrackEdit());
  prepared->m_source = original.path; prepared->m_expected = original.stamp;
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
      auto value = *edit.fields[i];
      if (i >= 6 && !value.empty()) {
        auto const old = Value(expected, i); auto const slash = old.find('/');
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
        if (type.isEmpty() && !skippedUntyped) { skippedUntyped = true; continue; }
        replacement.append(old);
      }
      pictures = replacement;
      Require(file.setComplexProperties("PICTURE", pictures),
              Tr("This file cannot store the replacement artwork."));
    }
    Require(file.save(), Tr("Could not save the working copy."));
  }
  {
    TagLib::FileRef verify(prepared->m_temp.c_str(), false);
    Require(!verify.isNull() && verify.file()->isValid(),
            Tr("The saved metadata failed validation."));
    auto const actual = verify.properties();
    for (auto it = expected.begin(); it != expected.end(); ++it)
      Require(actual.contains(it->first) && actual[it->first] == it->second,
              Tr("Metadata preservation check failed. The original has not been changed."));
    for (size_t i = 0; i < kEditFieldCount; ++i)
      if (edit.fields[i] && edit.fields[i]->empty())
        Require(!actual.contains(keys[i]), Tr("A cleared field did not save correctly."));
    auto const savedPictures = verify.complexProperties("PICTURE");
    Require(savedPictures.size() == pictures.size(), Tr("Artwork preservation check failed."));
    for (unsigned i = 0; i < pictures.size(); ++i)
      Require(savedPictures[i]["data"].toByteVector() == pictures[i]["data"].toByteVector(),
              Tr("Artwork verification failed."));
  }
  Require(AudioHash(prepared->m_temp) == audio,
          Tr("Audio preservation check failed. The original has not been changed."));
  Handle output(CreateFileW(prepared->m_temp.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
  Require(output.value != INVALID_HANDLE_VALUE && FlushFileBuffers(output.value),
          Tr("Could not flush the replacement file to disk."));
  return prepared;
}
bool PreparedTrackEdit::commit(std::string& error) {
  try {
    {
      Handle lock(CreateFileW(m_source.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
      Require(lock.value != INVALID_HANDLE_VALUE,
              Tr("The audio file is locked by another application."));
      Require(Stamp(lock.value) == m_expected,
              Tr("The original changed while saving. Reopen the editor before trying again."));
    }
    if (!ReplaceFileW(m_source.c_str(), m_temp.c_str(), m_backup.c_str(), 0, nullptr, nullptr)) {
      DWORD const code = GetLastError();
      error = SystemError(Tr("Windows could not replace the audio file."), code);
      if (std::filesystem::exists(m_backup))
        error += " " + Fmt("Recovery copy: {}", PathToUtf8(m_backup));
      return false;
    }
    m_temp.clear();
    std::error_code ignored; std::filesystem::remove(m_backup, ignored);
    error.clear(); return true;
  } catch (const std::exception& e) { error = e.what(); return false; }
}
} // namespace vw
