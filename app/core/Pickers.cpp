// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/Pickers.h"

#include "util/Env.h"

#include <shobjidl.h>
#include <shlobj.h>
#include <wrl/client.h>

#include <utility>

namespace cr {
std::wstring PickAudioDestination(HWND owner, const std::wstring& name,
                                  const wchar_t* extension) {
  Microsoft::WRL::ComPtr<IFileSaveDialog> dialog;
  if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(&dialog)))) return {};
  std::wstring pattern = std::wstring(L"*.") + extension;
  COMDLG_FILTERSPEC filter{L"Audio Copy", pattern.c_str()};
  dialog->SetFileTypes(1, &filter);
  dialog->SetDefaultExtension(extension);
  dialog->SetFileName(name.c_str());
  dialog->SetTitle(L"Save New Audio Copy");
  dialog->SetOptions(FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_OVERWRITEPROMPT |
                    FOS_NOCHANGEDIR);
  PWSTR musicPath = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Music, 0, nullptr, &musicPath))) {
    Microsoft::WRL::ComPtr<IShellItem> music;
    if (SUCCEEDED(SHCreateItemFromParsingName(musicPath, nullptr, IID_PPV_ARGS(&music))))
      dialog->SetFolder(music.Get());
    CoTaskMemFree(musicPath);
  }
  if (FAILED(dialog->Show(owner))) return {};
  Microsoft::WRL::ComPtr<IShellItem> item;
  if (FAILED(dialog->GetResult(&item))) return {};
  PWSTR path = nullptr;
  if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) return {};
  std::wstring result(path); CoTaskMemFree(path); return result;
}

std::vector<std::wstring> PickPaths(HWND owner, bool folder, bool multi, bool images) {
  std::vector<std::wstring> out;
  // Tests set VW_TESTIMG to a picture's path, which is returned instead of showing the dialog.
  if (images && !folder) {
    if (auto testImage = vw::GetEnvVar(L"VW_TESTIMG"); testImage && !testImage->empty()) {
      out.push_back(std::move(*testImage));
      return out;
    }
  }
  Microsoft::WRL::ComPtr<IFileOpenDialog> dlg;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&dlg))))
    return out;
  DWORD opts = 0;
  if (FAILED(dlg->GetOptions(&opts))) return out;
  opts |= DWORD{FOS_FORCEFILESYSTEM} | DWORD{FOS_PATHMUSTEXIST} | DWORD{FOS_FILEMUSTEXIST};
  if (folder) opts |= DWORD{FOS_PICKFOLDERS};
  if (multi) opts |= DWORD{FOS_ALLOWMULTISELECT};
  if (FAILED(dlg->SetOptions(opts))) return out;
  if (!folder) {
    COMDLG_FILTERSPEC audio[] = {
        {.pszName = L"Audio Files",
         .pszSpec = L"*.mp3;*.flac;*.wav;*.m4a;*.ogg;*.aac;*.mp4;*.wma;*.oga"},
        {.pszName = L"All files", .pszSpec = L"*.*"}};
    COMDLG_FILTERSPEC pics[] = {
        {.pszName = L"Pictures", .pszSpec = L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp"},
        {.pszName = L"All files", .pszSpec = L"*.*"}};
    dlg->SetFileTypes(2, images ? pics : audio);
  }
  if (SUCCEEDED(dlg->Show(owner))) {
    Microsoft::WRL::ComPtr<IShellItemArray> items;
    if (SUCCEEDED(dlg->GetResults(&items)) && (items != nullptr)) {
      DWORD n = 0;
      items->GetCount(&n);
      for (DWORD i = 0; i < n; ++i) {
        Microsoft::WRL::ComPtr<IShellItem> it;
        if (SUCCEEDED(items->GetItemAt(i, &it)) && (it != nullptr)) {
          PWSTR p = nullptr;
          if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && (p != nullptr)) {
            out.emplace_back(p);
            CoTaskMemFree(p);
          }
        }
      }
    }
  }
  return out;
}

}  // namespace cr
