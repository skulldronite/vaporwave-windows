#include "app/Controller.h"
#include "core/App.h"
#include "core/FileAssoc.h"
#include "platform/Smtc.h"
#include "platform/TaskbarButtons.h"
#include "ui/Shell.h"
#include "ui/Window.h"
#include "util/Env.h"
#include "util/Log.h"
#include "util/Text.h"

#include <objbase.h>
#include <shellapi.h>
#include <timeapi.h>

using namespace cr;

static std::wstring g_startDest;

static WindowOptions ParseArgs() {
    WindowOptions o;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv && i < argc; ++i) {
        std::wstring a = argv[i];
        auto next = [&]() -> std::wstring { return i + 1 < argc ? argv[++i] : L""; };
        if (a == L"--hud")
            o.hud = true;
        else if (a == L"--idletest")
            o.idletest = true;
        else if (a == L"--noleave")
            o.noLeave = true;
        else if (a == L"--topmost")
            o.topmost = true;
        else if (a == L"--gallery")
            o.gallery = true;
        else if (a == L"--warp")
            o.warp = true;
        else if (a == L"--dest")
            g_startDest = next();
        else if (a == L"--page") {
            std::wstring v = next();
            o.page = v == L"grid" ? 1 : v == L"list" ? 2 : v == L"controls" ? 3 : 0;
        } else if (a == L"--autotest")
            o.autotestSeconds = _wtof(next().c_str());
        else if (a == L"--out")
            o.out = next();
        else if (a == L"--theme") {
            std::wstring v = next();
            o.theme = v == L"light" ? 1 : v == L"dark" ? 2 : 0;
        }
    }
    if (argv) LocalFree(argv);
    return o;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    timeBeginPeriod(1);  // accurate sleeps / timers for everything that is not paced by the display
    WindowOptions opt = ParseArgs();
    bool testRun = false;  // any --option means a test run: never hand over to / claim the single instance
    {
        int n = 0;
        LPWSTR* av = CommandLineToArgvW(GetCommandLineW(), &n);
        for (int i = 1; av && i < n; ++i)
            if (wcsncmp(av[i], L"--", 2) == 0) testRun = true;
        if (av) LocalFree(av);
    }
    if (!testRun && ForwardToRunningInstance(CommandLineFiles()))
        return 0;  // a second launch hands its files to the running window

    vw::Controller ctl;
    ctl.init();  // user data, library cache, audio device, last session
    SetController(&ctl);

    int rc = 0;
    {
        Window w;
        if (!w.create(inst, opt)) {
            MessageBoxW(nullptr, L"Could not start the graphics system.", L"Vaporwave", MB_ICONERROR);
            return 1;
        }
        vw::Smtc smtc;
        smtc.init(w.hwnd());
        ctl.setSmtc(&smtc);
        std::unique_ptr<Shell> shell;
        if (!opt.gallery) {
            shell = std::make_unique<Shell>(w);
            w.setRoot(shell->root());
            if (!g_startDest.empty()) {  // tests: open a page at start-up
                static const std::pair<const wchar_t*, Dest> names[] = {
                    {L"tracks", Dest::Tracks}, {L"albums", Dest::Albums},       {L"artists", Dest::Artists},
                    {L"genres", Dest::Genres}, {L"playlists", Dest::Playlists}, {L"favourites", Dest::Favourites},
                    {L"fx", Dest::Effects},    {L"files", Dest::Files},         {L"settings", Dest::Settings}};
                for (auto& n : names)
                    if (g_startDest == n.first) shell->navigate(n.second);
            }
            w.onTick = [&](double dt) { shell->tick(dt); };
            w.onKey = [&](const KeyEvent& e) { return shell->key(e); };
            ctl.onToast = [](const std::string& t) {
                if (H()) H()->showToast(Wide(t));
            };
        }
        vw::TaskbarButtons taskbar;
        const UINT taskbarMsg = RegisterWindowMessageW(L"TaskbarButtonCreated");
        ChangeWindowMessageFilterEx(w.hwnd(), taskbarMsg, MSGFLT_ALLOW, nullptr);
        ChangeWindowMessageFilterEx(w.hwnd(), WM_COPYDATA, MSGFLT_ALLOW, nullptr);
        w.onMessage = [&](UINT m, WPARAM wp, LPARAM lp, LRESULT& res) -> bool {
            if (m == taskbarMsg) {
                taskbar.init(w.hwnd());
                return true;
            }
            if (m == WM_COMMAND) {
                vw::MediaCommand c = vw::TaskbarButtons::fromCommand(wp);
                if (c != vw::MediaCommand::None) {
                    ctl.command(c);
                    res = 0;
                    return true;
                }
            }
            if (m == WM_COPYDATA) {
                std::vector<std::string> files;
                if (ParseForwardedFiles(lp, files)) {
                    if (IsIconic(w.hwnd())) ShowWindow(w.hwnd(), SW_RESTORE);
                    SetForegroundWindow(w.hwnd());
                    if (!files.empty()) ctl.openPaths(files);
                    res = TRUE;
                    return true;
                }
            }
            if (m == WM_DROPFILES) {
                HDROP drop = (HDROP)wp;
                UINT n = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
                std::vector<std::string> files;
                for (UINT i = 0; i < n; ++i) {
                    wchar_t buf[MAX_PATH * 2];
                    if (DragQueryFileW(drop, i, buf, (UINT)std::size(buf))) files.push_back(vw::Narrow(buf));
                }
                DragFinish(drop);
                if (!files.empty()) ctl.openPaths(files);
                res = 0;
                return true;
            }
            return false;
        };
        auto prevTick = w.onTick;
        w.onTick = [&, prevTick](double dt) {
            if (prevTick) prevTick(dt);
            taskbar.setPlaying(ctl.audio.playing());
        };
        if (!testRun) {
            // "Open with" / Default apps entries point at this exe. Tests set VW_NOREG so they never touch the
            // user's registry.
            if (!vw::HasEnvVar(L"VW_NOREG")) RegisterFileAssociations();
            std::vector<std::string> files;
            for (const std::wstring& f : CommandLineFiles())
                files.push_back(vw::Narrow(f));
            if (!files.empty()) ctl.openPaths(files);
        }
        rc = w.run();
        ctl.setSmtc(nullptr);
        smtc.shutdown();
        shell.reset();
    }
    ctl.shutdown();
    CoUninitialize();
    return rc;
}
