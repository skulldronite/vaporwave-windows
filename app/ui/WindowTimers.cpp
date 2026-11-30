#include "core/Anim.h"
#include "core/App.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/WindowInternal.h"
#include "util/File.h"
#include "util/Log.h"
#include "util/Text.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <limits>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

double window_detail::ProcCpuMs() {
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    const auto kernel = (uint64_t{k.dwHighDateTime} << 32u) | k.dwLowDateTime;
    const auto user = (uint64_t{u.dwHighDateTime} << 32u) | u.dwLowDateTime;
    return static_cast<double>(kernel + user) / 10000.0;
}

void Window::onTimer(WPARAM w) {
    auto* const h = m_hwnd;
    if (w == kTimerTip) {
        KillTimer(h, kTimerTip);
        showTip();
        return;
    }
    if (w == kTimerTick) {
        double const now = NowMs();
        double const dt = (now - m_lastTick) / 1000.0;
        m_lastTick = now;
        if (!m_deferred.empty()) {
            auto const run = std::move(m_deferred);
            m_deferred.clear();
            for (auto const& f : run)
                f();
        }
        if (onTick) onTick(dt);
        return;
    }
    if (w == kTimerToast) {
        if (NowMs() >= m_toastUntil) {
            KillTimer(h, kTimerToast);
            m_toast.animateTo(0, 220);
            requestFrame();
        }
        return;
    }
    if (w == kTimerStart) {
        KillTimer(h, kTimerStart);
        if (m_opt.autotestSeconds > 0) {
            if (m_bench == nullptr) {  // the moving bar the autotest measures is part of the gallery only
                vw::Log("autotest: no animation test bar to run (it needs --gallery); closing");
                DestroyWindow(h);
                return;
            }
            m_bench->running = true;
            m_bench->t0 = NowMs();
            m_autotestT0 = m_bench->t0;
            requestFrame();
            SetTimer(h, kTimerStop,
                     static_cast<UINT>(std::clamp(m_opt.autotestSeconds * 1000, double{USER_TIMER_MINIMUM},
                                                  double{USER_TIMER_MAXIMUM})),
                     nullptr);
        } else if (m_opt.idletest) {
            m_cpu0Ms = ProcCpuMs();
            m_wallStart = NowMs();
            SetTimer(h, kTimerIdleEnd, 6000, nullptr);
        }
    } else if (w == kTimerStop) {
        KillTimer(h, kTimerStop);
        finishAutotest();
    } else if (w == kTimerIdleEnd) {
        KillTimer(h, kTimerIdleEnd);
        finishAutotest();
    }
}

void Window::finishAutotest() {
    const vw::OpenedFile out = vw::OpenFile(m_opt.out, L"a");
    if (out.file) {
        const char* renderer = m_gfx.software() ? "software" : "gpu";
        if (m_opt.idletest) {
            const double cpuMs = ProcCpuMs() - m_cpu0Ms;
            const double wallMs = NowMs() - m_wallStart;
            const double cpuPercent = wallMs > 0 ? 100.0 * cpuMs / wallMs : 0.0;
            static_cast<void>(std::fprintf(out.file.get(), "CR idle | idle cpu %.2f %% of one core over %.1f s | %s\n",
                                           cpuPercent, wallMs / 1000, renderer));
        } else {
            static_cast<void>(
                std::fprintf(out.file.get(), "CR autotest | %.3f | %.3f | %s\n", m_autotestT0, NowMs(), renderer));
        }
    } else {
        vw::Log("autotest: cannot write '{}': {}", vw::PathToUtf8(m_opt.out).c_str(),
                vw::ErrnoMessage(out.error).c_str());
    }
    DestroyWindow(m_hwnd);
}

}  // namespace cr
