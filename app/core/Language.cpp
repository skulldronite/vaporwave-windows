// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/Language.h"

#include "core/App.h"
#include "util/I18n.h"

namespace cr {
namespace {
std::function<void()>& Rebuilder() {
  static std::function<void()> rebuild;
  return rebuild;
}
}  // namespace

void SetInterfaceRebuilder(std::function<void()> rebuild) { Rebuilder() = std::move(rebuild); }

void ChangeLanguage(const std::string& code) {
  if (code == vw::CurrentLanguage().code || !vw::SetLanguage(code)) return;
  Ctl().user.settings.language = code;
  Ctl().user.markDirty();
  if (Rebuilder()) Rebuilder()();
}

}  // namespace cr
