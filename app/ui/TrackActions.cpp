#include "ui/TrackActions.h"

#include "ui/Widget.h"
#include "util/Text.h"

#include <shlobj.h>

namespace cr {
void ShowTrackInExplorer(const std::string& path) {
    PIDLIST_ABSOLUTE item = nullptr;
    HRESULT result = SHParseDisplayName(vw::Widen(path).c_str(), nullptr, &item, 0, nullptr);
    if (SUCCEEDED(result) && item != nullptr) {
        PIDLIST_ABSOLUTE folder = ILCloneFull(item);
        if (folder != nullptr) {
            if (ILRemoveLastID(folder) != FALSE) {
                PCUITEMID_CHILD child = ILFindLastID(item);
                result = SHOpenFolderAndSelectItems(folder, 1, &child, 0);
            } else {
                result = E_FAIL;
            }
            CoTaskMemFree(folder);
        } else {
            result = E_OUTOFMEMORY;
        }
    }
    CoTaskMemFree(item);
    if (FAILED(result)) H()->showToast(L"Could not show this file in File Explorer");
}
}  // namespace cr
