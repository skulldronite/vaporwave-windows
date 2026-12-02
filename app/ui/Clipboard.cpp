#include "ui/Clipboard.h"

#include "ui/Widget.h"

#include <cstring>

namespace cr {
bool CopyTextToClipboard(const std::wstring& text) {
    SIZE_T const bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory == nullptr) return false;
    void* buffer = GlobalLock(memory);
    if (buffer == nullptr) {
        GlobalFree(memory);
        return false;
    }
    std::memcpy(buffer, text.c_str(), bytes);
    GlobalUnlock(memory);
    if (OpenClipboard(H()->hwnd()) == FALSE) {
        GlobalFree(memory);
        return false;
    }
    bool const copied = EmptyClipboard() != FALSE && SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
    bool const closed = CloseClipboard() != FALSE;
    if (!copied) GlobalFree(memory);
    return copied && closed;
}
}  // namespace cr
