// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "core/ExportJobs.h"
#include "library/TagReader.h"

#include <chrono>
#include <thread>

namespace vw::tests {
void BackgroundExportChecks() {
  auto const source = TestPath("background-source.wav");
  auto bytes = MakeWave(2);
  WriteBytes(source, bytes);
  Track track;
  Check(ReadTrackInfo(source, track), "background export source");
  ExportOptions options;
  options.source = track;
  options.end = track.durationSec;
  options.speed = options.pitch = .85f;
  options.title = "Background Copy";
  options.destination = TestPath("background-copy.flac");
  cr::ExportJobs jobs;
  auto const wait = [&] {
    auto const until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (jobs.busy() && std::chrono::steady_clock::now() < until) {
      jobs.poll();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    Check(!jobs.busy(), "background worker completes independently of a dialog");
  };
  Check(jobs.start(options), "first export starts");
  Check(!jobs.start(options), "simultaneous exports cannot replace the active job");
  // Mutating the editor's options must not affect the running snapshot.
  options.title = "Later Edit";
  wait();
  Check(jobs.state == cr::ExportJobs::State::Saved, "background export succeeded");
  Track saved;
  Check(ReadTrackInfo(jobs.result.path, saved) && saved.title == "Background Copy",
        "worker retains metadata snapshot");
  auto const firstRevision = jobs.revision;
  options.destination = TestPath("background-cancel.flac");
  Check(jobs.start(options), "next job can start after completion");
  jobs.cancel();
  wait();
  Check(jobs.state == cr::ExportJobs::State::Cancelled && jobs.revision > firstRevision,
        "cancellation is delivered without retaining the editor");
  Check(!std::filesystem::exists(options.destination), "cancelled copy leaves no partial output");
  options.destination = source;
  Check(jobs.start(options), "invalid output is reported asynchronously");
  wait();
  Check(jobs.state == cr::ExportJobs::State::Failed && !jobs.message.empty(),
        "failed export retains a readable error");
  Check(std::filesystem::file_size(source) == bytes.size(), "original source is retained");
}
}  // namespace vw::tests
