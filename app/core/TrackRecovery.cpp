// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/TrackRecovery.h"
#include "util/Apartment.h"
#include "util/Env.h"
#include "util/Log.h"
#include "util/Text.h"
#include "json/json.hpp"
#include "util/I18n.h"
#include <shlobj.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include <array>
#include <algorithm>
#include <fstream>
#include <mutex>
#include <stdexcept>

namespace cr {
namespace {
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;
std::mutex recoveryMutex;
struct Handle {
  HANDLE value = INVALID_HANDLE_VALUE;
  explicit Handle(HANDLE h) : value(h) {}
  ~Handle() { close(); }
  void close() {
    if (value != INVALID_HANDLE_VALUE) CloseHandle(value);
    value = INVALID_HANDLE_VALUE;
  }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  explicit operator bool() const { return value != INVALID_HANDLE_VALUE; }
};
std::wstring ErrorText(const std::wstring& action) {
  DWORD const error = GetLastError();
  wchar_t text[512]{};
  FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr, error, 0, text, 512, nullptr);
  return std::wstring(action) + L" " + text;
}
std::string NewId() {
  GUID id{};
  if (FAILED(CoCreateGuid(&id))) throw std::runtime_error(Tr("Recovery identifier failed"));
  wchar_t text[40]{}; StringFromGUID2(id, text, 40);
  return vw::Narrow(text);
}
fs::path RecoveryRoot() {
  fs::path root;
  if (vw::HasEnvVar(L"VAPORWAVE_DATA_DIR")) root = vw::AppDataDir();
  else {
    PWSTR local = nullptr;
    HRESULT const result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local);
    if (SUCCEEDED(result) && local) root = fs::path(local) / L"Vaporwave";
    CoTaskMemFree(local);
    if (root.empty()) throw std::runtime_error(Tr("Local recovery storage unavailable"));
  }
  wchar_t volume[MAX_PATH]{};
  if (!GetVolumePathNameW(root.c_str(), volume, MAX_PATH) || GetDriveTypeW(volume) != DRIVE_FIXED)
    throw std::runtime_error(Tr("Recovery storage must be on a local fixed drive"));
  return root / Tr(L"track-recovery");
}
bool ValidId(const std::string& id) {
  if (id.size() != 38 || id.front() != '{' || id.back() != '}') return false;
  return id.find_first_not_of("{}0123456789ABCDEFabcdef-") == std::string::npos;
}
bool SaveRecord(const fs::path& folder, const TrackRecoveryEntry& entry, bool restored = false) {
  auto const data = nlohmann::json{{"version", 1}, {"id", entry.id},
      {"original", vw::Narrow(entry.original)}, {"backup", vw::Narrow(entry.backup)},
      {"recycled", entry.recycled}, {"restored", restored}}.dump(2);
  auto const temp = folder / L"record.tmp";
  {
    Handle file(CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr));
    DWORD written = 0;
    if (!file ||
        !WriteFile(file.value, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) ||
        written != data.size() || !FlushFileBuffers(file.value))
      return false;
  }
  return MoveFileExW(temp.c_str(), (folder / L"record.json").c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}
bool ReadRecord(const fs::path& folder, TrackRecoveryEntry& entry) {
  std::ifstream input(folder / L"record.json", std::ios::binary);
  if (!input) return false;
  auto const json = nlohmann::json::parse(input);
  if (json.value("version", 0) != 1 || json.value("restored", false)) return false;
  entry.id = json.at("id").get<std::string>();
  entry.original = vw::Widen(json.at("original").get<std::string>());
  entry.backup = vw::Widen(json.at("backup").get<std::string>());
  entry.recycled = json.value("recycled", false);
  return ValidId(entry.id) && folder.filename() == fs::path(entry.id) &&
         fs::path(entry.original).is_absolute() && fs::path(entry.backup).is_absolute();
}
bool Rewind(HANDLE file) {
  LARGE_INTEGER zero{};
  return SetFilePointerEx(file, zero, nullptr, FILE_BEGIN) != FALSE;
}
bool CopyAndVerify(HANDLE source, const fs::path& target) {
  Handle output(CreateFileW(target.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr));
  if (!output || !Rewind(source)) return false;
  std::array<unsigned char, 65536> sourceBytes{}, copiedBytes{};
  DWORD read = 0, written = 0;
  for (;;) {
    if (!ReadFile(source, sourceBytes.data(), static_cast<DWORD>(sourceBytes.size()), &read,
                  nullptr))
      return false;
    if (!read) break;
    if (!WriteFile(output.value, sourceBytes.data(), read, &written, nullptr) || written != read)
      return false;
  }
  if (!FlushFileBuffers(output.value) || !Rewind(source) || !Rewind(output.value)) return false;
  for (;;) {
    DWORD copied = 0;
    if (!ReadFile(source, sourceBytes.data(), static_cast<DWORD>(sourceBytes.size()), &read,
                  nullptr) ||
        !ReadFile(output.value, copiedBytes.data(), static_cast<DWORD>(copiedBytes.size()), &copied,
                  nullptr))
      return false;
    if (read != copied ||
        !std::equal(sourceBytes.begin(), sourceBytes.begin() + read, copiedBytes.begin())) {
      SetLastError(ERROR_CRC); return false;
    }
    if (!read) return true;
  }
}
class RecycleSink final : public Microsoft::WRL::RuntimeClass<
    Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IFileOperationProgressSink> {
 public:
  std::wstring destination;
  HRESULT result = E_FAIL;
  IFACEMETHODIMP StartOperations() override { return S_OK; }
  IFACEMETHODIMP FinishOperations(HRESULT) override { return S_OK; }
  IFACEMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
  IFACEMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override {
    return S_OK;
  }
  IFACEMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
  IFACEMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT,
                              IShellItem*) override {
    return S_OK;
  }
  IFACEMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
  IFACEMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT,
                              IShellItem*) override {
    return S_OK;
  }
  IFACEMETHODIMP PreDeleteItem(DWORD flags, IShellItem*) override {
    // Refuse a permanent-delete fallback, including when the bin is disabled or inaccessible.
    return (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) ? S_OK : E_ABORT;
  }
  IFACEMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT status, IShellItem* recycled) override {
    result = status;
    if (SUCCEEDED(status) && recycled) {
      PWSTR path = nullptr;
      if (SUCCEEDED(recycled->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) destination = path;
      CoTaskMemFree(path);
    }
    return S_OK;
  }
  IFACEMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
  IFACEMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT,
                             IShellItem*) override {
    return S_OK;
  }
  IFACEMETHODIMP UpdateProgress(UINT, UINT) override { return S_OK; }
  IFACEMETHODIMP ResetTimer() override { return S_OK; }
  IFACEMETHODIMP PauseTimer() override { return S_OK; }
  IFACEMETHODIMP ResumeTimer() override { return S_OK; }
};
}  // namespace

bool IsNetworkTrack(const std::wstring& path) {
  if (path.starts_with(L"\\\\") && !path.starts_with(L"\\\\?\\")) return true;
  if (path.starts_with(L"\\\\?\\UNC\\")) return true;
  wchar_t root[MAX_PATH]{};
  return GetVolumePathNameW(path.c_str(), root, MAX_PATH) && GetDriveTypeW(root) == DRIVE_REMOTE;
}
bool RecycleLocalTrack(const std::wstring& path, std::wstring* recycledPath) {
  vw::ComApartment apartment(COINIT_APARTMENTTHREADED);
  wchar_t root[MAX_PATH]{};
  DWORD const attributes = GetFileAttributesW(path.c_str());
  if (!apartment.ok() || attributes == INVALID_FILE_ATTRIBUTES ||
      (attributes & FILE_ATTRIBUTE_DIRECTORY) ||
      !GetVolumePathNameW(path.c_str(), root, MAX_PATH) || GetDriveTypeW(root) != DRIVE_FIXED)
    return false;
  ComPtr<IFileOperation> operation;
  if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&operation))))
    return false;
  if (FAILED(operation->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE |
                                          FOFX_ADDUNDORECORD | FOFX_EARLYFAILURE | FOF_NOERRORUI |
                                          FOF_NOCONFIRMATION | FOF_SILENT)))
    return false;
  auto sink = Microsoft::WRL::Make<RecycleSink>();
  ComPtr<IShellItem> item;
  if (!sink || FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item))) ||
      FAILED(operation->DeleteItem(item.Get(), sink.Get())) ||
      FAILED(operation->PerformOperations()))
    return false;
  BOOL aborted = FALSE;
  if (FAILED(operation->GetAnyOperationsAborted(&aborted)) || aborted || FAILED(sink->result) ||
      sink->destination.empty() || GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
    return false;
  if (recycledPath) *recycledPath = sink->destination;
  return true;
}

TrackFileResult PermanentlyDeleteNetworkTrack(const std::wstring& path) {
  if (!IsNetworkTrack(path))
    return {false, Tr(L"Only network files can be permanently deleted here.")};
  // Open the selected entry itself, not a reparse target. Do not accept folders.
  Handle source(CreateFileW(path.c_str(), DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                            nullptr, OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr));
  if (!source) return {false, ErrorText(Tr(L"Could not open the network file for deletion."))};
  BY_HANDLE_FILE_INFORMATION info{};
  if (!GetFileInformationByHandle(source.value, &info))
    return {false, ErrorText(Tr(L"Could not inspect the network file."))};
  if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
    return {false, Tr(L"Only individual audio files can be deleted.")};
  FILE_DISPOSITION_INFO disposition{TRUE};
  if (!SetFileInformationByHandle(source.value, FileDispositionInfo, &disposition,
                                  sizeof(disposition)))
    return {false, ErrorText(Tr(L"Could not permanently delete the network file."))};
  source.close();
  return {true, {}};
}

std::vector<TrackRecoveryEntry> ListTrackRecovery() {
  std::scoped_lock lock(recoveryMutex);
  std::vector<TrackRecoveryEntry> entries;
  try {
    auto const root = RecoveryRoot();
    if (!fs::exists(root)) return entries;
    for (auto const& folder : fs::directory_iterator(root)) {
      if (!folder.is_directory()) continue;
      try {
        TrackRecoveryEntry entry;
        if (ReadRecord(folder.path(), entry)) entries.push_back(std::move(entry));
      } catch (...) { /* Preserve unreadable records; do not discard recovery files. */ }
    }
  } catch (...) {}
  return entries;
}

TrackFileResult RestoreDeletedTrack(const std::string& id) {
  std::scoped_lock lock(recoveryMutex);
  fs::path temp;
  try {
    if (!ValidId(id)) return {false, Tr(L"Invalid recovery record.")};
    auto const folder = RecoveryRoot() / fs::path(id);
    TrackRecoveryEntry entry;
    if (!ReadRecord(folder, entry)) return {false, Tr(L"This recovery record is unavailable.")};
    fs::path const target(entry.original);
    if (GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES)
      return {false,
              Tr(L"A file already exists at the original location. Nothing was overwritten.")};
    auto const parent = target.parent_path();
    DWORD const attributes = GetFileAttributesW(parent.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
      return {
          false,
          Tr(L"The original folder is unavailable. Reconnect the network drive and try again.")};
    Handle source(CreateFileW(entry.backup.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!source)
      return {
          false,
          Tr(L"The recovery copy is unavailable. It may have been removed from the Recycle Bin.")};
    temp = parent / fs::path(L".vaporwave-restore-" + vw::Widen(NewId()) + L".tmp");
    if (!CopyAndVerify(source.value, temp)) {
      auto message =
          ErrorText(Tr(L"Could not verify the restored copy. The recovery copy was kept."));
      std::error_code ignored; fs::remove(temp, ignored);
      return {false, message};
    }
    // No REPLACE_EXISTING: races and filename conflicts cannot overwrite user files.
    if (!MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH)) {
      auto message =
          ErrorText(Tr(L"Could not restore to the original location. Nothing was overwritten."));
      std::error_code ignored; fs::remove(temp, ignored);
      return {false, message};
    }
    if (!SaveRecord(folder, entry, true))
      return {true, Tr(L"Track restored. Its recovery record could not be marked complete.")};
    source.close();
    // Recycled copies stay in Windows' bin until the user empties it. Do not manipulate $I
    // metadata.
    if (!entry.recycled) { std::error_code ignored; fs::remove(entry.backup, ignored); }
    return {true, {}};
  } catch (...) {
    if (!temp.empty()) { std::error_code ignored; fs::remove(temp, ignored); }
    return {false, Tr(L"Restore could not finish. The recovery copy was kept.")};
  }
}
}  // namespace cr
