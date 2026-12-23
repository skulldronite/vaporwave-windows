// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// A timing log for hunting input lag: slow steps (and input messages that waited in the queue) are
// written to the normal log, at most kMaxLines per run. Off unless VW_LAGLOG=1 is set before the
// app starts; when it is off every call is a cheap flag test.
#include "util/Log.h"

#include <windows.h>

#include <chrono>
#include <format>
#include <utility>

namespace cr::lag {

[[nodiscard]] inline bool Enabled() {
  static bool const on = [] {
    wchar_t value[8] = {};
    DWORD const n = GetEnvironmentVariableW(L"VW_LAGLOG", value, 8);
    return n != 0 && value[0] != L'0';
  }();
  return on;
}

inline constexpr int kMaxLines = 3000;

// Writes one line of the lag log (nothing once kMaxLines have been written).
template <class... Args>
void Note(std::format_string<Args...> fmt, Args&&... args) {
  static int lines = 0;
  if (!Enabled() || lines >= kMaxLines) return;
  ++lines;
  vw::Log("lag: {}", std::format(fmt, std::forward<Args>(args)...));
}

// Logs `name` when the scope took longer than `warnMs`.
class Span {
 public:
  Span(const char* name, double warnMs)
      : m_name(name), m_warnMs(warnMs), m_start(std::chrono::steady_clock::now()) {}
  Span(const Span&) = delete;
  Span& operator=(const Span&) = delete;
  Span(Span&&) = delete;
  Span& operator=(Span&&) = delete;
  ~Span() {
    try {
      if (!Enabled()) return;
      double const ms =
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_start)
              .count();
      if (ms > m_warnMs) Note("{} took {:.1f} ms", m_name, ms);
    } catch (...) {
      vw::LogFailed();
    }
  }

 private:
  const char* m_name;
  double m_warnMs;
  std::chrono::steady_clock::time_point m_start;
};

}  // namespace cr::lag
