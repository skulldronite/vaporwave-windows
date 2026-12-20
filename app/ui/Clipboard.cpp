// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Clipboard.h"

#include "ui/Widget.h"

#include <cstring>
#include <memory>

namespace cr {
namespace {
struct GlobalMemoryDeleter {
  void operator()(void* memory) const { GlobalFree(memory); }
};
}  // namespace
bool CopyTextToClipboard(const std::wstring& text) {
  SIZE_T const bytes = (text.size() + 1) * sizeof(wchar_t);
  std::unique_ptr<void, GlobalMemoryDeleter> memory(GlobalAlloc(GMEM_MOVEABLE, bytes));
  if (memory == nullptr) return false;
  void* buffer = GlobalLock(memory.get());
  if (buffer == nullptr) return false;
  std::memcpy(buffer, text.c_str(), bytes);
  GlobalUnlock(memory.get());
  if (OpenClipboard(H()->hwnd()) == FALSE) return false;
  bool copied = EmptyClipboard() != FALSE;
  if (copied) {
    HGLOBAL const handle = memory.get();
    copied = SetClipboardData(CF_UNICODETEXT, memory.release()) != nullptr;
    if (!copied) memory.reset(handle);
  }
  bool const closed = CloseClipboard() != FALSE;
  return copied && closed;
}
}  // namespace cr
