// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <type_traits>

// C++ Core Guidelines ownership annotation for resources managed by external APIs.
// The pointed-to resource must be released by its recipient using the matching API.
namespace gsl {
template <class Pointer>
  requires std::is_pointer_v<Pointer>
using owner = Pointer;
}  // namespace gsl
