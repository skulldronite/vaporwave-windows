#pragma once
#include <string>

namespace cr {
// Copies UTF-16 text, transferring allocation ownership only when Windows accepts it.
bool CopyTextToClipboard(const std::wstring& text);
}  // namespace cr
