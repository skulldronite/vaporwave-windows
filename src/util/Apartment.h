// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include <objbase.h>

namespace vw {

// Declare before COM objects: their destructors must run before the apartment is closed.
class ComApartment {
 public:
  explicit ComApartment(DWORD model = COINIT_MULTITHREADED)
      : m_result(CoInitializeEx(nullptr, model)) {}
  ~ComApartment() {
    if (SUCCEEDED(m_result)) CoUninitialize();
  }
  ComApartment(const ComApartment&) = delete;
  ComApartment& operator=(const ComApartment&) = delete;
  ComApartment(ComApartment&&) = delete;
  ComApartment& operator=(ComApartment&&) = delete;
  [[nodiscard]] bool ok() const { return SUCCEEDED(m_result); }

 private:
  HRESULT m_result;
};

}  // namespace vw
