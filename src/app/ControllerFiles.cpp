// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "app/Controller.h"
#include "library/TagReader.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>

namespace vw {
namespace fs = std::filesystem;
// Files and folders
void Controller::addLibraryFolder(const std::string& dir) {
  auto& folders = user.settings.folders;
  bool known = false;
  for (auto const& f : folders)
    if (EqualsNoCase(f, dir)) known = true;
  if (!known) folders.push_back(dir);
  user.markDirty();
  lib.setFolders(folders);
  lib.rescan(false);
  toast(Fmt("Scanning {}...", Narrow(PathFromUtf8(dir).filename().wstring())));
}

void Controller::removeLibraryFolder(const std::string& dir) {
  auto& folders = user.settings.folders;
  std::erase_if(folders, [&](const std::string& f) { return EqualsNoCase(f, dir); });
  user.markDirty();
  lib.setFolders(folders);
  lib.rescan(false);
}

void Controller::openPaths(const std::vector<std::string>& paths) {
  std::vector<std::string> files;
  for (const std::string& p : paths) {
    std::error_code ec;
    fs::path const fp = PathFromUtf8(p);
    if (fs::is_directory(fp, ec)) {
      std::vector<std::string> inDir;
      for (auto it = fs::recursive_directory_iterator(
               fp, fs::directory_options::skip_permission_denied, ec);
           !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        std::wstring e = it->path().extension().wstring();
        std::ranges::transform(e, e.begin(),
                               [](wchar_t ch) { return static_cast<wchar_t>(towlower(ch)); });
        if (it->is_regular_file(ec) && IsPlayableExtension(e) && !IsOwnWorkingCopy(it->path()))
          inDir.push_back(PathToUtf8(it->path()));
      }
      std::ranges::sort(inDir);
      files.insert(files.end(), inDir.begin(), inDir.end());
    } else {
      std::wstring e = fp.extension().wstring();
      std::ranges::transform(e, e.begin(),
                             [](wchar_t ch) { return static_cast<wchar_t>(towlower(ch)); });
      if (IsPlayableExtension(e)) files.push_back(p);
    }
  }
  if (files.empty()) {
    if (!paths.empty()) toast(Tr("No playable audio files found"));
    return;
  }
  std::string const first = files[0];
  files.erase(files.begin());
  playExternal(first, files);
}

void Controller::playExternal(const std::string& path, const std::vector<std::string>& more) {
  Track t;
  if (!lib.openExternal(path, t)) {
    toast(Tr("Couldn't open that file"));
    return;
  }
  user.addRecent(path, t.title, t.sizeBytes);
  ++userSerial;
  std::vector<TrackId> ids{t.id};
  for (const std::string& p : more) {
    Track x;
    if (lib.openExternal(p, x)) ids.push_back(x.id);
  }
  playIds(ids, 0, false);
  if (!m_audioMissing)  // keep the message that says it could not play
    toast(ids.size() > 1 ? Fmt("Playing {} files", ids.size()) : Fmt("Playing {}", t.title));
}

}  // namespace vw
