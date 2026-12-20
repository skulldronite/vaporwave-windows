// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SettingsInternal.h"

namespace cr {
std::shared_ptr<Page> MakeSettingsPage() {
  return std::make_shared<settings_detail::SettingsPage>();
}
}  // namespace cr
