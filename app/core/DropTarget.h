#pragma once
// Files dragged onto the window from Explorer or any other OLE drag source. The cursor shows "copy" while files are
// over the window, and the dropped paths are handed to a callback on the UI thread.
//
// Register with RegisterDragDrop after OleInitialize on the window's thread, and call RevokeDragDrop before the window
// is destroyed (Window does both, see Window::setFileDropHandler).
#include <windows.h>
#include <oleidl.h>
#include <wrl/implements.h>

#include <functional>
#include <string>
#include <vector>

namespace cr {

class FileDropTarget final
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IDropTarget> {
public:
    using DropHandler = std::function<void(const std::vector<std::wstring>& paths)>;

    explicit FileDropTarget(DropHandler onDrop);

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD keyState, POINTL point, DWORD* effect) override;
    HRESULT STDMETHODCALLTYPE DragOver(DWORD keyState, POINTL point, DWORD* effect) override;
    HRESULT STDMETHODCALLTYPE DragLeave() override;
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD keyState, POINTL point, DWORD* effect) override;

private:
    DropHandler m_onDrop;
    bool m_hasFiles = false;  // the data being dragged over the window carries a file list
};

}  // namespace cr
