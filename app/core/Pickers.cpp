#include "core/Pickers.h"

#include "util/Env.h"

#include <shobjidl.h>
#include <wrl/client.h>

#include <utility>

namespace cr {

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
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return out;
    DWORD opts = 0;
    if (FAILED(dlg->GetOptions(&opts))) return out;
    opts |= DWORD{FOS_FORCEFILESYSTEM} | DWORD{FOS_PATHMUSTEXIST} | DWORD{FOS_FILEMUSTEXIST};
    if (folder) opts |= DWORD{FOS_PICKFOLDERS};
    if (multi) opts |= DWORD{FOS_ALLOWMULTISELECT};
    if (FAILED(dlg->SetOptions(opts))) return out;
    if (!folder) {
        COMDLG_FILTERSPEC audio[] = {
            {.pszName = L"Audio files", .pszSpec = L"*.mp3;*.flac;*.wav;*.m4a;*.ogg;*.aac;*.mp4;*.wma;*.oga"},
            {.pszName = L"All files", .pszSpec = L"*.*"}};
        COMDLG_FILTERSPEC pics[] = {{.pszName = L"Pictures", .pszSpec = L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp"},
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
