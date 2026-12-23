// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/DropTarget.h"

#include "util/I18n.h"
#include "util/Log.h"

#include <shellapi.h>
#include <shlobj.h>

#include <exception>
#include <new>
#include <utility>

namespace cr {

namespace {

// A file list (CF_HDROP) in global memory: the format Explorer and other shells offer for dragged
// files.
FORMATETC FileListFormat() {
  return FORMATETC{.cfFormat = CF_HDROP,
                   .ptd = nullptr,
                   .dwAspect = DVASPECT_CONTENT,
                   .lindex = -1,
                   .tymed = TYMED_HGLOBAL};
}

bool OffersFiles(IDataObject* data) {
  if (data == nullptr) return false;
  FORMATETC format = FileListFormat();
  return data->QueryGetData(&format) == S_OK;
}

void DescribeDrop(IDataObject* data, bool play) {
  if (data == nullptr) return;
  HGLOBAL const memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DROPDESCRIPTION));
  if (memory == nullptr) return;
  auto* description = static_cast<DROPDESCRIPTION*>(GlobalLock(memory));
  if (description == nullptr) {
    GlobalFree(memory);
    return;
  }
  description->type = play ? DROPIMAGE_COPY : DROPIMAGE_INVALID;
  if (play) wcscpy_s(description->szMessage, Tr(L"Play").c_str());
  GlobalUnlock(memory);
  FORMATETC format{
      .cfFormat = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(CFSTR_DROPDESCRIPTION)),
      .ptd = nullptr,
      .dwAspect = DVASPECT_CONTENT,
      .lindex = -1,
      .tymed = TYMED_HGLOBAL};
  STGMEDIUM medium{};
  medium.tymed = TYMED_HGLOBAL;
  medium.hGlobal = memory;
  if (FAILED(data->SetData(&format, &medium, TRUE))) ReleaseStgMedium(&medium);
}

// "Copy" when the drag source allows it (the files are opened, never moved), otherwise nothing.
DWORD ChooseEffect(bool hasFiles, DWORD allowed) {
  return hasFiles && (allowed & DROPEFFECT_COPY) != 0 ? DWORD{DROPEFFECT_COPY}
                                                      : DWORD{DROPEFFECT_NONE};
}

// Every path in a dropped file list, each read at its full length (paths longer than MAX_PATH
// included).
std::vector<std::wstring> ReadFileList(HDROP drop) {
  std::vector<std::wstring> paths;
  const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
  paths.reserve(count);
  for (UINT i = 0; i < count; ++i) {
    const UINT length = DragQueryFileW(drop, i, nullptr, 0);
    if (length == 0) continue;
    std::wstring path(length + 1, L'\0');
    const UINT copied = DragQueryFileW(drop, i, path.data(), length + 1);
    if (copied == 0) continue;
    path.resize(copied);
    paths.push_back(std::move(path));
  }
  return paths;
}

}  // namespace

FileDropTarget::FileDropTarget(HWND window, DropHandler onDrop)
    : m_onDrop(std::move(onDrop)), m_window(window) {
  CoCreateInstance(CLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_helper));
}

HRESULT STDMETHODCALLTYPE FileDropTarget::DragEnter(IDataObject* data, DWORD /*keyState*/,
                                                    POINTL point, DWORD* effect) {
  if (effect == nullptr) return E_INVALIDARG;
  m_hasFiles = OffersFiles(data);
  *effect = ChooseEffect(m_hasFiles, *effect);
  m_data = data;
  DescribeDrop(data, *effect != DROPEFFECT_NONE);
  POINT position{.x = point.x, .y = point.y};
  if (m_helper != nullptr) m_helper->DragEnter(m_window, data, &position, *effect);
  return S_OK;
}

HRESULT STDMETHODCALLTYPE FileDropTarget::DragOver(DWORD /*keyState*/, POINTL point,
                                                   DWORD* effect) {
  if (effect == nullptr) return E_INVALIDARG;
  *effect = ChooseEffect(m_hasFiles, *effect);
  POINT position{.x = point.x, .y = point.y};
  if (m_helper != nullptr) m_helper->DragOver(&position, *effect);
  return S_OK;
}

HRESULT STDMETHODCALLTYPE FileDropTarget::DragLeave() {
  if (m_helper != nullptr) m_helper->DragLeave();
  DescribeDrop(m_data.Get(), false);
  m_data.Reset();
  m_hasFiles = false;
  return S_OK;
}

HRESULT STDMETHODCALLTYPE FileDropTarget::Drop(IDataObject* data, DWORD /*keyState*/, POINTL point,
                                               DWORD* effect) {
  if (effect == nullptr) return E_INVALIDARG;
  const DWORD allowed = *effect;
  *effect = DROPEFFECT_NONE;
  m_hasFiles = false;
  POINT position{.x = point.x, .y = point.y};
  if (m_helper != nullptr)
    m_helper->Drop(data, &position, ChooseEffect(OffersFiles(data), allowed));
  DescribeDrop(m_data.Get(), false);
  m_data.Reset();
  if (data == nullptr) return E_INVALIDARG;

  FORMATETC format = FileListFormat();
  STGMEDIUM medium{};
  const HRESULT got = data->GetData(&format, &medium);
  if (FAILED(got)) return got;
  // COM methods must not let exceptions escape into the drag source's process: they are reported as
  // failures. The medium is released exactly once, after the paths have been copied out of it.
  std::vector<std::wstring> paths;
  HRESULT result = S_OK;
  try {
    if (medium.tymed == TYMED_HGLOBAL && medium.hGlobal != nullptr) {
      // For CF_HDROP the global memory handle is itself the HDROP that DragQueryFileW reads.
      paths = ReadFileList(static_cast<HDROP>(medium.hGlobal));
    }
  } catch (const std::bad_alloc&) {
    result = E_OUTOFMEMORY;
  } catch (const std::exception& error) {
    vw::Log("drop: reading the dropped file list failed: {}", error.what());
    result = E_FAIL;
  }
  ReleaseStgMedium(&medium);
  if (FAILED(result) || paths.empty()) return result;

  *effect = ChooseEffect(true, allowed);
  if (*effect == DROPEFFECT_NONE) return S_OK;
  try {
    if (m_onDrop) m_onDrop(paths);
  } catch (const std::exception& error) {
    vw::Log("drop: opening the dropped files failed: {}", error.what());
    return E_FAIL;
  }
  return S_OK;
}

}  // namespace cr
