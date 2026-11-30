#include "util/Log.h"

#include <windows.h>
#include <shlobj.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace vw {

namespace fs = std::filesystem;

static std::mutex g_logMutex;
static FILE* g_logFile = nullptr;
static bool g_logOpened = false;
static fs::path g_logPath;

fs::path AppDataDir() {
    static fs::path dir = [] {
        PWSTR p = nullptr;
        fs::path base;
        // Test runs point this somewhere disposable so they never touch the user's real data.
        wchar_t override_[MAX_PATH];
        if (GetEnvironmentVariableW(L"VAPORWAVE_DATA_DIR", override_, MAX_PATH) > 0) {
            std::error_code ec;
            fs::create_directories(override_, ec);
            return fs::path(override_);
        }
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p)) && p) {
            base = p;
            CoTaskMemFree(p);
        } else {
            base = fs::current_path();
        }
        fs::path d = base / L"Vaporwave";
        std::error_code ec;
        fs::create_directories(d, ec);
        return d;
    }();
    return dir;
}

void SetLogFile(const fs::path& file) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile && g_logFile != stdout) fclose(g_logFile);
    g_logFile = nullptr;
    g_logOpened = true;
    g_logPath = file;
    if (file.empty())
        g_logFile = stdout;
    else
        g_logFile = _wfopen(file.c_str(), L"wb");
}

void Log(const char* fmt, ...) {
    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);

    std::lock_guard<std::mutex> lock(g_logMutex);
    if (!g_logOpened) {
        g_logOpened = true;
        g_logFile = _wfopen((AppDataDir() / L"vaporwave.log").c_str(), L"wb");
    }
    using namespace std::chrono;
    auto ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() % 1000000;
    if (g_logFile) {
        std::fprintf(g_logFile, "[%7lld.%03lld] %s\n", (long long)(ms / 1000), (long long)(ms % 1000), msg);
        std::fflush(g_logFile);
    }
    OutputDebugStringA(msg);
    OutputDebugStringA("\n");
}

}  // namespace vw
