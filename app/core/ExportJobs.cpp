// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/ExportJobs.h"

#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <chrono>

namespace cr {
ExportJobs& BackgroundExports() {
  static ExportJobs jobs;
  return jobs;
}
ExportJobs::~ExportJobs() {
  try {
    cancel();
    if (m_job.valid()) m_job.wait();
  } catch (const std::exception& error) {
    vw::Log("export jobs did not shut down cleanly: {}", error.what());
  }
}
bool ExportJobs::start(vw::ExportOptions next) {
  poll();
  if (busy()) return false;
  auto status = std::make_shared<vw::ExportProgress>();
  auto work =
      std::async(std::launch::async, [next, status] { return vw::SaveAudioCopy(next, *status); });
  options = std::move(next);
  progress = std::move(status);
  m_job = std::move(work);
  result = {};
  offerFlac = false;
  state = State::Running;
  message = Tr(L"Exporting Audio");
  ++revision;
  return true;
}
void ExportJobs::cancel() const {
  if (busy()) progress->cancel.store(true);
}
void ExportJobs::poll() {
  if (!busy() || !m_job.valid() ||
      m_job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    return;
  try {
    result = m_job.get();
    state = result.cancelled ? State::Cancelled : State::Saved;
    message = result.cancelled ? Tr(L"Export cancelled") : Tr(L"Audio copy saved");
  } catch (const vw::Mp3ProtectionError&) {
    state = State::Failed;
    offerFlac = true;
    message = Tr(L"This MP3 needs more peak correction. Save as FLAC to keep your edited audio.");
  } catch (const std::exception& e) {
    state = State::Failed;
    message = vw::Widen(e.what());
  }
  ++revision;
}
}  // namespace cr
