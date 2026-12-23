// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <algorithm>
#include <iterator>

namespace cr {
// What `probe` returns for the first item it finds something in (a null result means "not here").
template <class Range, class Probe>
[[nodiscard]] auto FirstFound(const Range& range, Probe probe) {
  decltype(probe(*std::begin(range))) found{};
  static_cast<void>(std::ranges::any_of(range, [&](auto const& item) {
    found = probe(item);
    return found != nullptr;
  }));
  return found;
}
}  // namespace cr
