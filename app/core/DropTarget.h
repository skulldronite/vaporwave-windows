// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Files dragged onto the window from Explorer or any other OLE drag source. The cursor shows "copy"
// while files are over the window, and the dropped paths are handed to a callback on the UI thread.
//
// Register with RegisterDragDrop after OleInitialize on the window's thread, and call
// RevokeDragDrop before the window is destroyed (Window does both, see Window::setFileDropHandler).
#include <windows.h>
#include <oleidl.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <functional>
#include <string>
#include <vector>

namespace cr {

class FileDropTarget final
    : public Microsoft::WRL::RuntimeClass<
          Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IDropTarget> {
 public:
  using DropHandler = std::function<void(const std::vector<std::wstring>& paths)>;

  FileDropTarget(HWND window, DropHandler onDrop);

  HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL point,
                                      DWORD* effect) override;
  HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL point, DWORD* effect) override;
  HRESULT STDMETHODCALLTYPE DragLeave() override;
  HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD, POINTL point, DWORD* effect) override;

 private:
  DropHandler m_onDrop;
  HWND m_window;
  Microsoft::WRL::ComPtr<IDropTargetHelper> m_helper;
  Microsoft::WRL::ComPtr<IDataObject> m_data;
  bool m_hasFiles = false;  // the data being dragged over the window carries a file list
};

}  // namespace cr
