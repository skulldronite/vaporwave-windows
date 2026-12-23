// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/Pickers.h"

#include "util/Env.h"
#include "util/I18n.h"

#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <utility>

namespace cr {
std::wstring PickBackupFile(HWND owner, bool save) {
  // Tests set VW_TESTBACKUP to a file, which is used instead of showing the dialog.
  if (auto test = vw::GetEnvVar(L"VW_TESTBACKUP"); test && !test->empty()) return *test;
  Microsoft::WRL::ComPtr<IFileDialog> dialog;
  if (FAILED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr,
                              CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
    return {};
  const std::wstring kind = Tr(L"Vaporwave Backup");
  const std::wstring all = Tr(L"All files");
  COMDLG_FILTERSPEC filters[] = {{.pszName = kind.c_str(), .pszSpec = L"*.xml"},
                                 {.pszName = all.c_str(), .pszSpec = L"*.*"}};
  dialog->SetFileTypes(2, filters);
  dialog->SetDefaultExtension(L"xml");
  if (save) dialog->SetFileName(L"Vaporwave Backup.xml");
  DWORD options = 0;
  if (FAILED(dialog->GetOptions(&options))) return {};
  dialog->SetOptions(options | DWORD{FOS_FORCEFILESYSTEM} | DWORD{FOS_NOCHANGEDIR} |
                     (save ? DWORD{FOS_OVERWRITEPROMPT} : DWORD{FOS_FILEMUSTEXIST}));
  if (FAILED(dialog->Show(owner))) return {};
  Microsoft::WRL::ComPtr<IShellItem> item;
  if (FAILED(dialog->GetResult(&item))) return {};
  PWSTR path = nullptr;
  if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) return {};
  std::wstring result(path);
  CoTaskMemFree(path);
  return result;
}

std::wstring PickAudioDestination(HWND owner, const std::wstring& name, const wchar_t* extension) {
  Microsoft::WRL::ComPtr<IFileSaveDialog> dialog;
  if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&dialog))))
    return {};
  std::wstring const pattern = std::wstring(L"*.") + extension;
  const std::wstring copyName = Tr(L"Audio Copy");
  COMDLG_FILTERSPEC const filter{.pszName = copyName.c_str(), .pszSpec = pattern.c_str()};
  dialog->SetFileTypes(1, &filter);
  dialog->SetDefaultExtension(extension);
  dialog->SetFileName(name.c_str());
  dialog->SetTitle(Tr(L"Save New Audio Copy").c_str());
  dialog->SetOptions(DWORD{FOS_FORCEFILESYSTEM} | DWORD{FOS_PATHMUSTEXIST} |
                     DWORD{FOS_OVERWRITEPROMPT} | DWORD{FOS_NOCHANGEDIR});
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
  std::wstring result(path);
  CoTaskMemFree(path);
  return result;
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
    const std::wstring audioName = Tr(L"Audio Files");
    const std::wstring picsName = Tr(L"Pictures");
    const std::wstring allName = Tr(L"All files");
    COMDLG_FILTERSPEC audio[] = {
        {.pszName = audioName.c_str(),
         .pszSpec = L"*.mp3;*.flac;*.wav;*.m4a;*.ogg;*.aac;*.mp4;*.wma;*.oga"},
        {.pszName = allName.c_str(), .pszSpec = L"*.*"}};
    COMDLG_FILTERSPEC pics[] = {
        {.pszName = picsName.c_str(), .pszSpec = L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp"},
        {.pszName = allName.c_str(), .pszSpec = L"*.*"}};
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
