#include "util/Log.h"

#include "util/Env.h"
#include "util/File.h"

#include <windows.h>
#include <shlobj.h>

#include <array>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace vw {

namespace fs = std::filesystem;

namespace {

// Everything the log keeps between calls, guarded by one mutex.
struct LogState {
    std::mutex mutex;
    UniqueFile file;        // the log file, when one is open
    bool toStdout = false;  // SetLogFile({}) sends the log to stdout instead
    bool opened = false;    // the first Log() opens the default file unless SetLogFile() already chose

    [[nodiscard]] std::FILE* target() const { return toStdout ? stdout : file.get(); }
};

LogState& State() {
    static LogState state;
    return state;
}

}  // namespace

fs::path AppDataDir() {
    static const fs::path dir = [] {
        std::error_code ec;
        // Test runs point this somewhere disposable so they never touch the user's real data.
        if (const auto overridden = GetEnvVar(L"VAPORWAVE_DATA_DIR"); overridden && !overridden->empty()) {
            fs::path d{*overridden};
            fs::create_directories(d, ec);
            return d;
        }
        fs::path base;
        PWSTR known = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &known)) && known != nullptr) {
            base = known;
        } else {
            base = fs::current_path(ec);
        }
        CoTaskMemFree(known);  // required even when the call fails; accepts nullptr
        fs::path d = base / L"Vaporwave";
        fs::create_directories(d, ec);
        return d;
    }();
    return dir;
}

void SetLogFile(const fs::path& file) {
    LogState& log = State();
    const std::scoped_lock lock(log.mutex);
    log.file.reset();
    log.opened = true;
    log.toStdout = file.empty();
    if (!log.toStdout) log.file = OpenFile(file, L"wb").file;
}

void Log(const char* fmt, ...) {
    std::array<char, 2048> msg{};
    va_list args = nullptr;
    va_start(args, fmt);
    static_cast<void>(std::vsnprintf(msg.data(), msg.size(), fmt, args));
    va_end(args);

    using std::chrono::duration_cast;
    using std::chrono::milliseconds;
    using std::chrono::steady_clock;
    const long long ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() % 1000000;

    LogState& log = State();
    {
        const std::scoped_lock lock(log.mutex);
        if (!log.opened) {
            log.opened = true;
            log.file = OpenFile(AppDataDir() / L"vaporwave.log", L"wb").file;
        }
        if (std::FILE* out = log.target(); out != nullptr) {
            static_cast<void>(std::fprintf(out, "[%7lld.%03lld] %s\n", ms / 1000, ms % 1000, msg.data()));
            static_cast<void>(std::fflush(out));
        }
    }
    OutputDebugStringA(msg.data());
    OutputDebugStringA("\n");
}

}  // namespace vw
