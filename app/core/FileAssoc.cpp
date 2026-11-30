#include "core/FileAssoc.h"

#include "util/CommandLine.h"
#include "util/Log.h"
#include "util/Text.h"

#include <shellapi.h>
#include <shlobj.h>

#include <filesystem>
#include <limits>
#include <memory>

namespace cr {

namespace {
constexpr ULONG_PTR kForwardTag = 0x56575846;  // 'VWXF'
constexpr const wchar_t* kExts[] = {L".mp3", L".flac", L".wav", L".m4a", L".ogg"};
constexpr const wchar_t* kProgId = L"Vaporwave.AudioFile";

std::wstring ExePath() {
    wchar_t buf[MAX_PATH * 2];
    DWORD const n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    return {buf, n};
}

bool SetValue(HKEY root, const std::wstring& key, const wchar_t* name, const std::wstring& value) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return false;
    LONG const r = RegSetValueExW(k, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                                  static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool SetEmptyValue(HKEY root, const std::wstring& key, const wchar_t* name) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return false;
    LONG const r = RegSetValueExW(k, name, 0, REG_NONE, nullptr, 0);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

std::wstring GetValue(HKEY root, const std::wstring& key, const wchar_t* name) {
    wchar_t buf[1024]{};
    DWORD size = sizeof buf;
    const LSTATUS result = RegGetValueW(root, key.c_str(), name, RRF_RT_REG_SZ, nullptr, buf, &size);
    return result == ERROR_SUCCESS ? std::wstring(buf) : std::wstring{};
}

// The main window of another running instance: a top-level, unowned window with our class and title that belongs to
// a different process. FindWindowExW walks the top-level windows in Z order, filtered by class and title.
HWND FindRunningInstance() {
    const DWORD self = GetCurrentProcessId();
    HWND candidate = nullptr;
    while ((candidate = FindWindowExW(nullptr, candidate, L"VaporwaveCRWindow", L"Vaporwave")) != nullptr) {
        DWORD pid = 0;
        GetWindowThreadProcessId(candidate, &pid);
        if (pid != self && GetWindow(candidate, GW_OWNER) == nullptr) return candidate;
    }
    return nullptr;
}
}  // namespace

std::vector<std::wstring> CommandLineFiles() {
    std::vector<std::wstring> out;
    const auto argv = vw::CommandLineArgs();
    for (size_t i = 1; i < argv.size(); ++i) {
        const std::wstring& a = argv[i];
        if (a.starts_with(L"--")) {
            if (a == L"--dest" || a == L"--page" || a == L"--out" || a == L"--theme" || a == L"--autotest") ++i;
            continue;
        }
        out.push_back(a);
    }
    return out;
}

bool ForwardToRunningInstance(const std::vector<std::wstring>& files) {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\Vaporwave.SingleInstance");
    const DWORD error = GetLastError();
    static std::unique_ptr<void, decltype(&CloseHandle)> instanceLock(nullptr, &CloseHandle);
    instanceLock.reset(mutex);
    if (mutex == nullptr || error != ERROR_ALREADY_EXISTS) return false;  // we are the first
    HWND running = nullptr;
    for (int attempt = 0; attempt < 20 && running == nullptr; ++attempt) {  // the first instance may still be starting
        running = FindRunningInstance();
        if (running == nullptr) Sleep(150);
    }
    if (running == nullptr) return false;  // stale lock: just run normally
    std::wstring joined;
    for (const auto& f : files) {
        joined += f;
        joined += L'\n';
    }
    if (joined.size() >= std::numeric_limits<DWORD>::max() / sizeof(wchar_t)) return false;
    COPYDATASTRUCT cds{};
    cds.dwData = kForwardTag;
    cds.cbData = static_cast<DWORD>((joined.size() + 1) * sizeof(wchar_t));
    cds.lpData = joined.data();
    AllowSetForegroundWindow(ASFW_ANY);
    SendMessageW(running, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cds));
    return true;
}

bool ParseForwardedFiles(LPARAM lp, std::vector<std::string>& utf8Files) {
    auto const* cds = reinterpret_cast<COPYDATASTRUCT*>(lp);
    if (cds == nullptr || cds->dwData != kForwardTag || cds->lpData == nullptr || cds->cbData < sizeof(wchar_t) ||
        cds->cbData % sizeof(wchar_t) != 0)
        return false;
    std::wstring const all(reinterpret_cast<const wchar_t*>(cds->lpData), cds->cbData / sizeof(wchar_t));
    size_t start = 0;
    while (start < all.size()) {
        size_t end = all.find(L'\n', start);
        if (end == std::wstring::npos) end = all.size();
        std::wstring one = all.substr(start, end - start);
        while (!one.empty() && one.back() == L'\0')
            one.pop_back();
        if (!one.empty()) utf8Files.push_back(vw::PathToUtf8(std::filesystem::path(one)));
        start = end + 1;
    }
    return true;
}

void RegisterFileAssociations() {
    std::wstring const exe = ExePath();
    std::wstring const cmd = L"\"" + exe + L"\" \"%1\"";
    const std::wstring classes = L"Software\\Classes\\";
    // Nothing to do when the entries already point at this exe.
    if (GetValue(HKEY_CURRENT_USER, classes + kProgId + L"\\shell\\open\\command", nullptr) == cmd) return;

    HKEY u = HKEY_CURRENT_USER;
    SetValue(u, classes + kProgId, nullptr, L"Audio file");
    SetValue(u, classes + kProgId + L"\\DefaultIcon", nullptr, L"\"" + exe + L"\",0");
    SetValue(u, classes + kProgId + L"\\shell\\open", L"FriendlyAppName", L"Vaporwave");
    SetValue(u, classes + kProgId + L"\\shell\\open\\command", nullptr, cmd);

    std::wstring const app = classes + L"Applications\\Vaporwave.exe";
    SetValue(u, app, L"FriendlyAppName", L"Vaporwave");
    SetValue(u, app + L"\\shell\\open\\command", nullptr, cmd);
    SetValue(u, app + L"\\DefaultIcon", nullptr, L"\"" + exe + L"\",0");

    std::wstring const caps = L"Software\\Vaporwave\\Capabilities";
    SetValue(u, caps, L"ApplicationName", L"Vaporwave");
    SetValue(u, caps, L"ApplicationDescription", L"A music player for your own audio files");
    for (const wchar_t* e : kExts) {
        SetEmptyValue(u, app + L"\\SupportedTypes", e);
        SetValue(u, caps + L"\\FileAssociations", e, kProgId);
        SetEmptyValue(u, classes + e + L"\\OpenWithProgids", kProgId);
    }
    SetValue(u, L"Software\\RegisteredApplications", L"Vaporwave", caps);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    vw::Log("registered file associations for {}", vw::Narrow(exe));
}

void OpenDefaultAppsSettings() {
    RegisterFileAssociations();
    ShellExecuteW(nullptr, L"open", L"ms-settings:defaultapps?registeredAppUser=Vaporwave", nullptr, nullptr,
                  SW_SHOWNORMAL);
}

}  // namespace cr
