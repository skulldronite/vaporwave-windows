// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "util/XmlTree.h"

#include "util/Text.h"

#include <windows.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <xmllite.h>

#include <format>

namespace vw {
namespace {
using Microsoft::WRL::ComPtr;

constexpr uintmax_t kLargestFile = 512u << 20;
constexpr size_t kDeepest = 16;

bool Failed(HRESULT result, const char* step, std::string& error) {
  if (SUCCEEDED(result)) return false;
  error = std::format("{} failed (0x{:08X})", step, static_cast<uint32_t>(result));
  return true;
}

// XML cannot hold most control characters at all; a stray one in a tag must not stop a backup.
std::wstring Clean(const std::string& text) {
  std::wstring wide = Widen(text);
  std::erase_if(wide, [](wchar_t c) {
    return (c < 0x20 && c != L'\t' && c != L'\n' && c != L'\r') || c == 0xFFFE || c == 0xFFFF;
  });
  return wide;
}

HRESULT WriteNode(IXmlWriter* writer, const XmlNode& node) {
  HRESULT result = writer->WriteStartElement(nullptr, Clean(node.name).c_str(), nullptr);
  for (auto const& [key, value] : node.attributes)
    if (SUCCEEDED(result))
      result = writer->WriteAttributeString(nullptr, Clean(key).c_str(), nullptr,
                                            Clean(value).c_str());
  if (SUCCEEDED(result) && !node.text.empty())
    result = writer->WriteString(Clean(node.text).c_str());
  for (auto const& child : node.children)
    if (SUCCEEDED(result)) result = WriteNode(writer, child);
  return SUCCEEDED(result) ? writer->WriteEndElement() : result;
}

std::string Current(IXmlReader* reader, bool value) {
  const wchar_t* text = nullptr;
  UINT length = 0;
  HRESULT const result =
      value ? reader->GetValue(&text, &length) : reader->GetLocalName(&text, &length);
  return SUCCEEDED(result) && text != nullptr ? Narrow(std::wstring(text, length)) : std::string();
}

}  // namespace

bool WriteXmlFile(const std::filesystem::path& file, const XmlNode& root, std::string& error) {
  std::filesystem::path partial = file;
  partial += L".partial";
  {
    ComPtr<IStream> stream;
    ComPtr<IXmlWriter> writer;
    if (Failed(SHCreateStreamOnFileEx(partial.c_str(), STGM_CREATE | STGM_WRITE,
                                      FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &stream),
               "creating the file", error) ||
        Failed(CreateXmlWriter(IID_PPV_ARGS(&writer), nullptr), "starting XML", error) ||
        Failed(writer->SetOutput(stream.Get()), "starting XML", error))
      return false;
    writer->SetProperty(XmlWriterProperty_Indent, TRUE);
    if (Failed(writer->WriteStartDocument(XmlStandalone_Omit), "writing", error) ||
        Failed(WriteNode(writer.Get(), root), "writing", error) ||
        Failed(writer->WriteEndDocument(), "writing", error) ||
        Failed(writer->Flush(), "writing", error))
      return false;
  }
  if (MoveFileExW(partial.c_str(), file.c_str(), DWORD{MOVEFILE_REPLACE_EXISTING}) == 0) {
    error = "the file could not be replaced";
    DeleteFileW(partial.c_str());
    return false;
  }
  return true;
}

bool ReadXmlFile(const std::filesystem::path& file, XmlNode& root, std::string& error) {
  std::error_code ec;
  if (std::filesystem::file_size(file, ec) > kLargestFile || ec) {
    error = "the file is missing or too large";
    return false;
  }
  ComPtr<IStream> stream;
  ComPtr<IXmlReader> reader;
  if (Failed(SHCreateStreamOnFileEx(file.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE,
                                    FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream),
             "opening the file", error) ||
      Failed(CreateXmlReader(IID_PPV_ARGS(&reader), nullptr), "starting XML", error) ||
      Failed(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit),
             "starting XML", error) ||
      Failed(reader->SetInput(stream.Get()), "starting XML", error))
    return false;
  XmlNode document;
  std::vector<XmlNode*> open{&document};  // only the innermost node ever gains children
  XmlNodeType type = XmlNodeType_None;
  HRESULT result = S_OK;
  while ((result = reader->Read(&type)) == S_OK) {
    if (type == XmlNodeType_Element) {
      if (open.size() > kDeepest) {
        error = "the file is nested too deeply";
        return false;
      }
      bool const empty = reader->IsEmptyElement() != FALSE;
      XmlNode& node = open.back()->children.emplace_back();
      node.name = Current(reader.Get(), false);
      for (HRESULT a = reader->MoveToFirstAttribute(); a == S_OK; a = reader->MoveToNextAttribute())
        node.attributes.emplace_back(Current(reader.Get(), false), Current(reader.Get(), true));
      if (!empty) open.push_back(&node);
    } else if (type == XmlNodeType_Text || type == XmlNodeType_CDATA ||
               type == XmlNodeType_Whitespace) {
      // white space matters only inside an element that holds nothing else
      if (open.back()->children.empty()) open.back()->text += Current(reader.Get(), true);
    } else if (type == XmlNodeType_EndElement && open.size() > 1) {
      if (!open.back()->children.empty()) open.back()->text.clear();
      open.pop_back();
    }
  }
  if (Failed(result, "reading the file", error)) return false;
  if (document.children.size() != 1 || open.size() != 1) {
    error = "the file is not complete";
    return false;
  }
  root = std::move(document.children.front());
  return true;
}

}  // namespace vw
