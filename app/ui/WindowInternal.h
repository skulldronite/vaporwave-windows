// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include "ui/Window.h"

namespace cr {

class BenchBar : public Widget {
 public:
  BenchBar() {
    width = 560;
    height = 14;
    a11y.role = Role::Slider;
    a11y.name = L"Animation test";
  }
  void paint(Painter& p) override {
    Rect const r = localBounds();
    p.fillRound(r, r.h / 2, Pal().highest);
    float t = 0;
    if (running) {
      double const ms = FrameTimeMs() - t0;
      auto const ph = static_cast<float>(std::fmod(ms / 1400.0, 2.0));
      t = ph < 1 ? ph : 2 - ph;
    }
    float const w = 90;
    p.fillRound(Rect{.x = (r.w - w) * t, .y = 0, .w = w, .h = r.h}, r.h / 2, Pal().primary);
    if (running) invalidate();  // keep drawing frames for as long as it runs
  }
  bool running = false;
  double t0 = 0;
};

namespace window_detail {
inline constexpr wchar_t kClass[] = L"VaporwaveCRWindow";
// The window property that links a window handle to its Window object (SetPropW / GetPropW).
inline constexpr wchar_t kWindowProp[] = L"Vaporwave.Window";
// The Window whose CreateWindowExW call is in progress on this thread. WM_NCCREATE arrives before
// CreateWindowExW returns, and the window procedure takes the object from here to link it to the
// new handle.
Window*& CreatingWindow();
inline constexpr UINT_PTR kTimerStart = 1, kTimerStop = 2, kTimerIdleEnd = 3;
inline constexpr UINT_PTR kTimerTip = 4, kTimerToast = 5, kTimerTick = 6;
double ProcCpuMs();
void CollectFocusable(Widget* w, std::vector<Widget*>& out);
}  // namespace window_detail

}  // namespace cr
