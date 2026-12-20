// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Animation. A value that moves over time (a hover fade, a slide, a progress bar) is an
// AnimatedFloat. While at least one is moving the window keeps drawing frames paced by the display;
// when none is, the window draws nothing and uses no CPU.
#include <vector>

namespace cr {

using Easing = float (*)(float);
float EaseLinear(float t);
float EaseFastOutSlowIn(float t);  // Material cubic-bezier(0.4, 0, 0.2, 1)
// a spring with damping ratio 0.5 that settles at 1 after 2.5 oscillation periods (use duration
// = 2.5 * period): overshoots, like Android's medium-bouncy spring
float EaseSpring(float t);

// the time of the frame being drawn (milliseconds, steady clock), set by the window once per frame
double FrameTimeMs();
double NowMs();

class Animator {
 public:
  static Animator& I();
  void setFrameTime(double ms) { m_now = ms; }
  [[nodiscard]] double frameTime() const { return m_now; }
  // retires finished animations; true while something is still moving (another frame is needed)
  bool tick();
  [[nodiscard]] bool active() const { return !m_active.empty(); }

 private:
  friend class AnimatedFloat;
  std::vector<class AnimatedFloat*> m_active;
  double m_now = 0;
};

class AnimatedFloat {
 public:
  explicit AnimatedFloat(float v = 0) : m_from(v), m_to(v) {}
  ~AnimatedFloat();
  AnimatedFloat(AnimatedFloat&&) = delete;
  AnimatedFloat& operator=(AnimatedFloat&&) = delete;
  AnimatedFloat(const AnimatedFloat&) = delete;
  AnimatedFloat& operator=(const AnimatedFloat&) = delete;

  [[nodiscard]] float value() const;  // the value at the current frame time
  [[nodiscard]] float target() const { return m_to; }
  void set(float v);  // jump there at once
  void animateTo(float v, float ms, Easing e = EaseFastOutSlowIn);
  [[nodiscard]] bool moving() const { return m_registered; }

 private:
  friend class Animator;
  float m_from, m_to;
  double m_t0 = 0, m_dur = 0;
  Easing m_ease = EaseFastOutSlowIn;
  bool m_registered = false;
};

}  // namespace cr
