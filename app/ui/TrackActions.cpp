// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TrackActions.h"

#include "ui/Widget.h"
#include "util/I18n.h"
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
  if (FAILED(result)) H()->showToast(Tr(L"Could not show this file in File Explorer"));
}
}  // namespace cr
