// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/Language.h"

#include "core/App.h"
#include "util/I18n.h"

#include <vector>

namespace cr {
namespace {
std::function<void()>& Rebuilder() {
  static std::function<void()> rebuild;
  return rebuild;
}
std::vector<std::function<void()>>& Listeners() {
  static std::vector<std::function<void()>> listeners;
  return listeners;
}
}  // namespace

void SetInterfaceRebuilder(std::function<void()> rebuild) {
  Rebuilder() = std::move(rebuild);
}

void OnLanguageChanged(std::function<void()> listener) {
  Listeners().push_back(std::move(listener));
}

void ChangeLanguage(const std::string& code) {
  if (code == vw::CurrentLanguage().code || !vw::SetLanguage(code)) return;
  Ctl().user.settings.language = code;
  Ctl().user.markDirty();
  if (Rebuilder()) Rebuilder()();
  for (const auto& listener : Listeners())
    listener();
}

void RebuildInterface() {
  vw::SetLanguage(Ctl().user.settings.language);
  H()->applyTheme();
  H()->setPadBindings(Ctl().user.settings.padBindings);
  if (Rebuilder()) Rebuilder()();
  for (const auto& listener : Listeners())
    listener();
}

}  // namespace cr
