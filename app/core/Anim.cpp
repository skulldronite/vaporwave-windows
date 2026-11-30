#include "core/Anim.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

namespace cr {

float EaseLinear(float t) {
    return t;
}
float EaseOutCubic(float t) {
    float const u = 1 - t;
    return 1 - u * u * u;
}
float EaseFastOutSlowIn(float t) {
    // solve x(s) = t for the bezier (0.4, 0) (0.2, 1), then return y(s)
    const float x1 = 0.4f, y1 = 0.0f, x2 = 0.2f, y2 = 1.0f;
    float s = t;
    for (int i = 0; i < 8; ++i) {
        float const cx = 3 * x1 * s * (1 - s) * (1 - s) + 3 * x2 * s * s * (1 - s) + s * s * s - t;
        float const dx = 3 * x1 * (1 - s) * (1 - s) + 6 * (x2 - x1) * s * (1 - s) + 3 * (1 - x2) * s * s;
        if (std::fabs(dx) < 1e-6f) break;
        s -= cx / dx;
        s = std::clamp(s, 0.0f, 1.0f);
    }
    return 3 * y1 * s * (1 - s) * (1 - s) + 3 * y2 * s * s * (1 - s) + s * s * s;
}

float EaseSpring(float t) {
    if (t <= 0) return 0;
    if (t >= 1) return 1;
    const float w = 5.0f * std::numbers::pi_v<float> * t;
    return 1.0f - std::exp(-9.07f * t) * (std::cos(w) + std::numbers::inv_sqrt3_v<float> * std::sin(w));
}

double NowMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
double FrameTimeMs() {
    return Animator::I().frameTime();
}

Animator& Animator::I() {
    static Animator a;
    return a;
}

bool Animator::tick() {
    for (size_t i = 0; i < m_active.size();) {
        AnimatedFloat* a = m_active[i];
        if (m_now >= a->m_t0 + a->m_dur) {  // done: park on the target and stop asking for frames
            a->m_from = a->m_to;
            a->m_registered = false;
            m_active[i] = m_active.back();
            m_active.pop_back();
        } else
            ++i;
    }
    return !m_active.empty();
}

AnimatedFloat::~AnimatedFloat() {
    if (!m_registered) return;
    auto& v = Animator::I().m_active;
    v.erase(std::ranges::remove(v, this).begin(), v.end());
}

float AnimatedFloat::value() const {
    if (!m_registered) return m_to;
    double const t = (Animator::I().frameTime() - m_t0) / std::max(1.0, m_dur);
    if (t <= 0) return m_from;
    if (t >= 1) return m_to;
    return m_from + (m_to - m_from) * m_ease(static_cast<float>(t));
}

void AnimatedFloat::set(float v) {
    if (m_registered) {
        auto& a = Animator::I().m_active;
        a.erase(std::ranges::remove(a, this).begin(), a.end());
        m_registered = false;
    }
    m_from = m_to = v;
}

void AnimatedFloat::animateTo(float v, float ms, Easing e) {
    if (ms <= 0) {
        set(v);
        return;
    }
    float const cur = value();
    if (!m_registered && cur == v) return;
    m_from = cur;
    m_to = v;
    m_t0 = NowMs();
    m_dur = ms;
    m_ease = e;
    if (!m_registered) {
        m_registered = true;
        Animator::I().m_active.push_back(this);
    }
}

}  // namespace cr
