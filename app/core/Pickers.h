#pragma once
// The system file and folder dialogs.
#include <string>
#include <vector>
#include <windows.h>

namespace cr {

std::vector<std::wstring> PickPaths(HWND owner, bool folder, bool multi, bool images = false);

} // namespace cr
