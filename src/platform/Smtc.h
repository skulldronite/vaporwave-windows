// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "library/Track.h"

#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace vw {

enum class MediaCommand : std::uint8_t { None = 0, Play, Pause, Toggle, Next, Prev, Stop };

// System Media Transport Controls: the Windows volume flyout / lock screen media panel, and the
// keyboard's media keys (play/pause, next, previous) even while the app is in the background. All
// WinRT work happens on its own thread so the UI never blocks on it.
class Smtc {
 public:
  Smtc();
  ~Smtc();
  Smtc(const Smtc&) = delete;
  Smtc& operator=(const Smtc&) = delete;
  Smtc(Smtc&&) = delete;
  Smtc& operator=(Smtc&&) = delete;
  bool init(HWND hwnd);
  void shutdown();

  void setTrack(const Track& track, std::vector<uint8_t> cover);
  void clearTrack();
  void setPlaying(bool playing);

  // Button presses made in the system UI (polled by the UI thread once per frame).
  MediaCommand poll();
  bool ready() const { return m_ready.load(); }

 private:
  void threadMain(HWND hwnd);
  struct Job {
    enum class Kind : std::uint8_t { None, Track, Clear, Status };
    using enum Kind;
    Kind kind = None;
    ::vw::Track track;
    std::vector<uint8_t> cover;
    bool playing = false;
  };

  void enqueue(Job job);
  std::thread m_thread;
  std::mutex m_mutex;
  std::condition_variable m_cv;
  std::vector<Job> m_jobs;
  std::atomic<bool> m_quit{false};
  bool m_acceptJobs = false;  // protected by m_mutex, also false after asynchronous startup failure
  std::atomic<bool> m_ready{false};
  // In-flight WinRT callbacks own the mailbox rather than borrowing the Smtc object's lifetime.
  std::shared_ptr<std::atomic<int>> m_command = std::make_shared<std::atomic<int>>(0);
};

}  // namespace vw
