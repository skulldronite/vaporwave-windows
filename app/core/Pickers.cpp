#include "core/Pickers.h"

#include "util/Env.h"

#include <shobjidl.h>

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
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg)))) return out;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    opts |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_FILEMUSTEXIST;
    if (folder) opts |= FOS_PICKFOLDERS;
    if (multi) opts |= FOS_ALLOWMULTISELECT;
    dlg->SetOptions(opts);
    if (!folder) {
        COMDLG_FILTERSPEC audio[] = {{L"Audio files", L"*.mp3;*.flac;*.wav;*.m4a;*.ogg;*.aac;*.mp4;*.wma;*.oga"},
                                     {L"All files", L"*.*"}};
        COMDLG_FILTERSPEC pics[] = {{L"Pictures", L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp"}, {L"All files", L"*.*"}};
        dlg->SetFileTypes(2, images ? pics : audio);
    }
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItemArray* items = nullptr;
        if (SUCCEEDED(dlg->GetResults(&items)) && items) {
            DWORD n = 0;
            items->GetCount(&n);
            for (DWORD i = 0; i < n; ++i) {
                IShellItem* it = nullptr;
                if (SUCCEEDED(items->GetItemAt(i, &it)) && it) {
                    PWSTR p = nullptr;
                    if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                        out.push_back(p);
                        CoTaskMemFree(p);
                    }
                    it->Release();
                }
            }
            items->Release();
        }
    }
    dlg->Release();
    return out;
}

}  // namespace cr
