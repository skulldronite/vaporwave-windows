// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Small XML documents as a tree, read and written with Windows' XmlLite. All text is UTF-8.

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace vw {

struct XmlNode {
  std::string name;
  std::vector<std::pair<std::string, std::string>> attributes;
  std::string text;
  std::vector<XmlNode> children;
  [[nodiscard]] std::string attribute(const std::string& wanted) const {
    for (auto const& [key, value] : attributes)
      if (key == wanted) return value;
    return {};
  }
};

// The file is replaced only once the new one is complete.
bool WriteXmlFile(const std::filesystem::path& file, const XmlNode& root, std::string& error);
// Refuses document type declarations, very large files and very deep nesting.
bool ReadXmlFile(const std::filesystem::path& file, XmlNode& root, std::string& error);

}  // namespace vw
