// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/BadCovers.h"

#include <mutex>
#include <unordered_set>

namespace cr {

namespace {
constexpr size_t kMaxRemembered = 4096;  // far more than a library has damaged covers

std::mutex& Mutex() {
  static std::mutex m;
  return m;
}
std::unordered_set<std::string>& Set() {
  static std::unordered_set<std::string> s;
  return s;
}
}  // namespace

bool CoverKnownBad(const std::string& signature) {
  std::scoped_lock const lock(Mutex());
  return Set().contains(signature);
}

void CoverMarkBad(const std::string& signature) {
  std::scoped_lock const lock(Mutex());
  if (Set().size() >= kMaxRemembered) Set().clear();  // a runaway list never grows without bound
  Set().insert(signature);
}

void CoverForgetAllBad() {
  std::scoped_lock const lock(Mutex());
  Set().clear();
}

}  // namespace cr
