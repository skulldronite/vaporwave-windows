// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "app/Controller.h"
#include "core/App.h"
#include "core/FileAssoc.h"
#include "core/Language.h"
#include "platform/Smtc.h"
#include "platform/TaskbarButtons.h"
#include "ui/Intro.h"
#include "ui/Shell.h"
#include "ui/Window.h"
#include "util/CommandLine.h"
#include "util/Env.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <ole2.h>
#include <timeapi.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cwchar>
#include <iterator>

using namespace cr;

namespace {

struct StartupOptions {
  WindowOptions window;
  std::wstring destination;
  std::string language;  // tests: show this language without saving it
  bool testRun = false;
};

double ParseTestSeconds(const std::wstring& text) {
  if (text.empty()) return 0;
  wchar_t* end = nullptr;
  errno = 0;
  const double seconds = std::wcstod(text.c_str(), &end);
  if (errno != 0 || end != text.c_str() + text.size() || !std::isfinite(seconds) || seconds < 0)
    return 0;
  return seconds;
}

StartupOptions ParseArgs() {
  StartupOptions startup;
  auto& o = startup.window;
  const auto argv = vw::CommandLineArgs();
  for (size_t i = 1; i < argv.size(); ++i) {
    const std::wstring& a = argv[i];
    if (a.starts_with(L"--")) startup.testRun = true;
    const auto next = [&]() -> std::wstring { return i + 1 < argv.size() ? argv[++i] : L""; };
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
      startup.destination = next();
    else if (a == L"--lang")
      startup.language = vw::Narrow(next());
    else if (a == L"--size") {  // WIDTHxHEIGHT in DIPs
      std::wstring const v = next();
      auto const x = v.find(L'x');
      if (x != std::wstring::npos) {
        o.width = std::clamp(_wtoi(v.substr(0, x).c_str()), 400, 4000);
        o.height = std::clamp(_wtoi(v.substr(x + 1).c_str()), 300, 3000);
      }
    }
    else if (a == L"--page") {
      std::wstring const v = next();
      if (v == L"grid")
        o.page = 1;
      else if (v == L"list")
        o.page = 2;
      else if (v == L"controls")
        o.page = 3;
      else
        o.page = 0;
    } else if (a == L"--autotest")
      o.autotestSeconds = ParseTestSeconds(next());
    else if (a == L"--out")
      o.out = next();
    else if (a == L"--theme") {
      std::wstring const v = next();
      if (v == L"light")
        o.theme = 1;
      else if (v == L"dark")
        o.theme = 2;
      else
        o.theme = 0;
    }
  }
  // The autotest times the gallery's moving bar, so it always runs on the gallery.
  if (o.autotestSeconds > 0) o.gallery = true;
  return startup;
}

// OLE on the UI thread for the lifetime of the object: a single-threaded COM apartment plus the OLE
// services that drag and drop onto the window needs. Every successful OleInitialize is paired with
// OleUninitialize.
class OleSession {
 public:
  OleSession() : m_ok(SUCCEEDED(OleInitialize(nullptr))) {}
  ~OleSession() {
    if (m_ok) OleUninitialize();
  }
  OleSession(const OleSession&) = delete;
  OleSession& operator=(const OleSession&) = delete;
  OleSession(OleSession&&) = delete;
  OleSession& operator=(OleSession&&) = delete;
  [[nodiscard]] bool ok() const { return m_ok; }

 private:
  bool m_ok;
};

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  const OleSession ole;
  if (!ole.ok()) {
    MessageBoxW(nullptr, L"Could not start the Windows component system (OLE).", L"Vaporwave",
                MB_ICONERROR);
    return 1;
  }
  timeBeginPeriod(1);  // accurate sleeps / timers for everything that is not paced by the display
  const auto startup = ParseArgs();
  const auto& opt = startup.window;
  const bool testRun = startup.testRun;
  if (!testRun && ForwardToRunningInstance(CommandLineFiles()))
    return 0;  // a second launch hands its files to the running window

  vw::Controller ctl;
  ctl.init(!testRun);  // tests do not consume first-launch defaults
  SetController(&ctl);
  vw::SetLanguage(startup.language.empty() ? ctl.user.settings.language : startup.language);

  int rc = 0;
  {
    Window w;
    if (!w.create(hInstance, opt)) {
      MessageBoxW(nullptr, L"Could not start the graphics system.", L"Vaporwave", MB_ICONERROR);
      return 1;
    }
    vw::Smtc smtc;
    smtc.init(w.hwnd());
    ctl.setSmtc(&smtc);
    std::unique_ptr<Shell> shell;
    std::shared_ptr<Intro> intro;
    if (!opt.gallery) {
      shell = std::make_unique<Shell>(w);
      if (!testRun && ctl.user.playIntro()) intro = std::make_shared<Intro>(shell->root());
      w.setRoot(intro ? std::static_pointer_cast<Widget>(intro) : shell->root());
      if (!startup.destination.empty()) {  // tests: open a page at start-up
        static const std::pair<const wchar_t*, Dest> names[] = {
            {L"tracks", Dest::Tracks},       {L"albums", Dest::Albums},
            {L"artists", Dest::Artists},     {L"genres", Dest::Genres},
            {L"playlists", Dest::Playlists}, {L"favourites", Dest::Favourites},
            {L"fx", Dest::Effects},          {L"files", Dest::Tracks},
            {L"settings", Dest::Settings}};
        for (const auto& n : names)
          if (startup.destination == n.first) shell->navigate(n.second);
      }
      cr::SetInterfaceRebuilder([&] {  // a new language: every widget is made again
        auto fresh = std::make_unique<Shell>(w);
        w.setRoot(fresh->root());
        fresh->navigate(Dest::Settings);
        shell.swap(fresh);
      });
      w.onTick = [&](double dt) { shell->tick(dt); };
      w.onPadCommand = [&](PadAction action) { shell->controllerCommand(action); };
      w.onPadVolume = [&](float delta) {
        ctl.setVolume(std::clamp(ctl.audio.volume() + delta, 0.0f, 1.0f));
      };
      w.setPadBindings(ctl.user.settings.padBindings);
      w.onKey = [&](const KeyEvent& e) {
        return intro && intro->active() ? intro->key(e) : shell->key(e);
      };
      ctl.onToast = [](const std::string& t) {
        if (H()) H()->showToast(Wide(t));
      };
    }
    vw::TaskbarButtons taskbar;
    cr::OnLanguageChanged([&taskbar] { taskbar.retranslate(); });
    const UINT taskbarMsg = RegisterWindowMessageW(L"TaskbarButtonCreated");
    ChangeWindowMessageFilterEx(w.hwnd(), taskbarMsg, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(w.hwnd(), WM_COPYDATA, MSGFLT_ALLOW, nullptr);
    w.onMessage = [&](UINT m, WPARAM wp, LPARAM lp, LRESULT& res) -> bool {
      if (m == taskbarMsg) {
        taskbar.init(w.hwnd());
        return true;
      }
      if (m == WM_COMMAND) {
        vw::MediaCommand const c = vw::TaskbarButtons::fromCommand(wp);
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
      return false;
    };
    // Files or folders dragged onto the window are opened like files passed on the command line.
    const bool acceptsDrops = w.setFileDropHandler([&ctl](const std::vector<std::wstring>& paths) {
      std::vector<std::string> files;
      files.reserve(paths.size());
      std::ranges::transform(paths, std::back_inserter(files),
                             [&](const std::wstring& path) { return vw::Narrow(path); });
      ctl.openPaths(files);
    });
    if (!acceptsDrops) vw::Log("start-up: dragging files onto the window is unavailable");
    auto const prevTick = w.onTick;
    w.onTick = [&, prevTick](double dt) {
      if (prevTick) prevTick(dt);
      taskbar.setPlaying(ctl.audio.playing());
    };
    if (!testRun) {
      // "Open with" / Default apps entries point at this exe. Tests set VW_NOREG so they never
      // touch the user's registry.
      if (!vw::HasEnvVar(L"VW_NOREG")) RegisterFileAssociations();
      std::vector<std::string> files;
      std::ranges::transform(CommandLineFiles(), std::back_inserter(files),
                             [&](const std::wstring& f) { return vw::Narrow(f); });
      if (!files.empty()) ctl.openPaths(files);
    }
    rc = w.run();
    ctl.setSmtc(nullptr);
    smtc.shutdown();
    shell.reset();
  }
  ctl.shutdown();
  return rc;
}
