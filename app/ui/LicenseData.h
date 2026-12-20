// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The third-party software and fonts Vaporwave contains, and the system parts it only uses. The
// full license texts are embedded in the program (RCDATA, see app/app.rc).
#include <string>
#include <vector>

namespace cr {

inline constexpr int kDisclaimerResource = 10;
inline constexpr int kVaporwaveLicenseResource = 19;

struct LicenseEntry {
  const wchar_t* name;
  const wchar_t* version;  // as vendored in third_party (empty for fonts and icons)
  const wchar_t* license;  // the short name of the license
  const wchar_t* use;      // what Vaporwave uses it for
  int resource;            // the RCDATA id of the full text
};

// a part of Windows that Vaporwave uses but does not ship
struct SystemPart {
  const wchar_t* name;
  const wchar_t* note;
};

[[nodiscard]] const std::vector<LicenseEntry>& LicenseEntries();
[[nodiscard]] const std::vector<SystemPart>& SystemParts();

// The text of an embedded resource as wide text with plain line breaks; a short note when the
// resource is not there.
[[nodiscard]] std::wstring LicenseText(int resource);

}  // namespace cr
