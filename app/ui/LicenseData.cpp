// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/LicenseData.h"

#include "util/I18n.h"
#include "util/Text.h"

#include <windows.h>

#include <algorithm>
#include <string_view>

namespace cr {

const std::vector<LicenseEntry>& LicenseEntries() {
  static const std::vector<LicenseEntry> entries = {
      {.name = L"LAME",
       .version = L"4.1",
       .license = L"LGPL 2.1",
       .use = TrNoop(L"Encodes MP3 exports. The replaceable DLL, corresponding source and build "
                     L"instructions are included with the release."),
       .resource = 21},
      {.name = L"FLAC",
       .version = L"1.5.0",
       .license = L"BSD-style Xiph license",
       .use = TrNoop(L"Encodes lossless FLAC exports."),
       .resource = 22},
      {.name = L"TagLib",
       .version = L"2.3.2",
       .license = L"Mozilla Public License 1.1",
       .use = TrNoop(L"Reads and writes track metadata. Unmodified source and its bundled UTF8-CPP "
                     L"license are included in the licenses folder."),
       .resource = 20},
      {.name = L"nlohmann/json",
       .version = L"3.12.0",
       .license = L"MIT",
       .use = TrNoop(L"Reads and writes the app's settings, library cache and playlists."),
       .resource = 11},
      {.name = L"miniaudio",
       .version = L"0.11.26",
       .license = L"Public domain or MIT No Attribution",
       .use = TrNoop(L"Plays sound through your audio device and decodes MP3, FLAC and WAV."),
       .resource = 12},
      {.name = L"Signalsmith Stretch",
       .version = L"1.3.2",
       .license = L"MIT",
       .use = TrNoop(L"Changes tempo and pitch without changing the other."),
       .resource = 13},
      {.name = L"Signalsmith Linear",
       .version = L"0.6.6",
       .license = L"MIT",
       .use = TrNoop(L"The fast Fourier transform used by Signalsmith Stretch."),
       .resource = 14},
      {.name = L"stb_vorbis",
       .version = L"1.25",
       .license = L"Public domain or MIT",
       .use = TrNoop(L"Decodes Ogg Vorbis files."),
       .resource = 15},
      {.name = L"Alex Brush",
       .version = L"",
       .license = L"SIL Open Font License 1.1",
       .use = TrNoop(L"The handwritten font of the start-up animation."),
       .resource = 16},
      {.name = L"Material Design icons",
       .version = L"",
       .license = L"Apache License 2.0",
       .use =
           TrNoop(L"Some of the player's button shapes (shuffle, repeat, favourite and others)."),
       .resource = 17},
  };
  return entries;
}

const std::vector<SystemPart>& SystemParts() {
  static const std::vector<SystemPart> parts = {
      {.name = L"Segoe UI Variable and Segoe Fluent Icons",
       .note =
           TrNoop(L"Fonts that come with Windows. Vaporwave draws with them but does not include "
                  L"them.")},
      {.name = L"Windows Media Foundation",
       .note = TrNoop(L"Decodes AAC and M4A files with the codecs that are part of Windows.")},
      {.name = L"Windows Imaging Component, Direct2D, DirectWrite, Direct3D, DirectComposition",
       .note =
           TrNoop(L"Windows graphics and image parts, used to draw the app and read cover art.")},
  };
  return parts;
}

std::wstring LicenseText(int resource) {
  HMODULE const module = GetModuleHandleW(nullptr);
  auto* const found = FindResourceW(module, MAKEINTRESOURCEW(resource), RT_RCDATA);
  HGLOBAL const loaded = found != nullptr ? LoadResource(module, found) : nullptr;
  if (loaded == nullptr) return Tr(L"The text of this license is not available in this build.");
  std::string_view bytes(static_cast<const char*>(LockResource(loaded)),
                         SizeofResource(module, found));
  if (bytes.starts_with("\xEF\xBB\xBF")) bytes.remove_prefix(3);  // a UTF-8 byte order mark
  std::wstring text = vw::Widen(std::string(bytes));
  std::erase(text, L'\r');  // the files have Windows line ends; one kind is enough
  while (!text.empty() && (text.back() == L'\n' || text.back() == L' '))
    text.pop_back();
  return text;
}

}  // namespace cr
