// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/TextInput.h"
namespace cr {
void ShowControllerKeyboard(const std::shared_ptr<TextInput>& input,
                            const std::shared_ptr<Widget>& parent);
}  // namespace cr
