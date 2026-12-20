#pragma once
// The system file and folder dialogs.
#include <windows.h>

#include <string>
#include <vector>

namespace cr {

std::vector<std::wstring> PickPaths(HWND owner, bool folder, bool multi, bool images = false);
std::wstring PickAudioDestination(HWND owner, const std::wstring& name,
                                  const wchar_t* extension);

}  // namespace cr
