// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/ExportAudio.h"

#include <cstdint>
#include <future>

namespace cr {
// UI-thread owned job state; the worker only receives immutable options and atomic progress.
class ExportJobs {
 public:
  ExportJobs() = default;
  ExportJobs(const ExportJobs&) = delete;
  ExportJobs& operator=(const ExportJobs&) = delete;
  ExportJobs(ExportJobs&&) = delete;
  ExportJobs& operator=(ExportJobs&&) = delete;
  enum class State : uint8_t { Idle, Running, Saved, Cancelled, Failed };
  ~ExportJobs();
  bool start(vw::ExportOptions next);
  void poll();
  void cancel() const;
  [[nodiscard]] bool busy() const { return state == State::Running; }
  State state = State::Idle;
  vw::ExportOptions options;
  vw::ExportResult result;
  std::wstring message;
  bool offerFlac = false;
  uint64_t revision = 0;
  std::shared_ptr<vw::ExportProgress> progress = std::make_shared<vw::ExportProgress>();

 private:
  std::future<vw::ExportResult> m_job;
};
ExportJobs& BackgroundExports();
}  // namespace cr
