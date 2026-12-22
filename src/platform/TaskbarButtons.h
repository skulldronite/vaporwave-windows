// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "platform/Smtc.h"

#include <windows.h>
#include <shobjidl.h>

namespace vw {

// Previous / Play-Pause / Next buttons in the taskbar thumbnail preview.
class TaskbarButtons {
 public:
  ~TaskbarButtons();
  TaskbarButtons() = default;
  TaskbarButtons(const TaskbarButtons&) = delete;
  TaskbarButtons& operator=(const TaskbarButtons&) = delete;
  TaskbarButtons(TaskbarButtons&&) = delete;
  TaskbarButtons& operator=(TaskbarButtons&&) = delete;
  // Called when Explorer announces the taskbar button exists ("TaskbarButtonCreated").
  void init(HWND hwnd);
  void setPlaying(bool playing);
  // The language changed: the thumbnail button tooltips are written again.
  void retranslate();
  // WM_COMMAND from a thumbnail button; returns the media command to run (or None).
  static MediaCommand fromCommand(WPARAM wParam);

 private:
  void makeIcons();
  HWND m_hwnd = nullptr;
  ITaskbarList3* m_list = nullptr;
  HICON m_prev = nullptr, m_next = nullptr, m_play = nullptr, m_pause = nullptr;
  bool m_playing = false, m_added = false;
};

}  // namespace vw
