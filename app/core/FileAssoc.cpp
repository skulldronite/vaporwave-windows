#include "core/FileAssoc.h"

#include "util/Log.h"
#include "util/Text.h"

#include <shellapi.h>
#include <shlobj.h>

#include <filesystem>

namespace cr {

namespace {
constexpr ULONG_PTR kForwardTag = 0x56575846;  // 'VWXF'
const wchar_t* kExts[] = {L".mp3", L".flac", L".wav", L".m4a", L".ogg"};
const wchar_t* kProgId = L"Vaporwave.AudioFile";
HANDLE g_instanceLock = nullptr;

std::wstring ExePath() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)std::size(buf));
    return std::wstring(buf, n);
}

bool SetValue(HKEY root, const std::wstring& key, const wchar_t* name, const std::wstring& value) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return false;
    LONG r =
        RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool SetEmptyValue(HKEY root, const std::wstring& key, const wchar_t* name) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return false;
    LONG r = RegSetValueExW(k, name, 0, REG_NONE, nullptr, 0);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

std::wstring GetValue(HKEY root, const std::wstring& key, const wchar_t* name) {
    wchar_t buf[1024];
    DWORD size = sizeof buf;
    DWORD type = 0;
    HKEY k = nullptr;
    if (RegOpenKeyExW(root, key.c_str(), 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return L"";
    LONG r = RegQueryValueExW(k, name, nullptr, &type, (BYTE*)buf, &size);
    RegCloseKey(k);
    return r == ERROR_SUCCESS && type == REG_SZ ? std::wstring(buf) : L"";
}

struct EnumCtx {
    DWORD self;
    HWND found;
};
BOOL CALLBACK FindOther(HWND h, LPARAM lp) {
    auto* c = reinterpret_cast<EnumCtx*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid == c->self) return TRUE;
    wchar_t title[64];
    if (GetWindowTextW(h, title, (int)std::size(title)) > 0 && std::wstring(title) == L"Vaporwave" &&
        GetWindow(h, GW_OWNER) == nullptr) {
        wchar_t cls[128];
        GetClassNameW(h, cls, (int)std::size(cls));
        if (std::wstring(cls) == L"VaporwaveCRWindow") {
            c->found = h;
            return FALSE;
        }
    }
    return TRUE;
}
}  // namespace

std::vector<std::wstring> CommandLineFiles() {
    std::vector<std::wstring> out;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv && i < argc; ++i) {
        std::wstring a = argv[i];
        if (a.rfind(L"--", 0) == 0) {
            if (a == L"--dest" || a == L"--page" || a == L"--out" || a == L"--theme" || a == L"--autotest") ++i;
            continue;
        }
        out.push_back(a);
    }
    if (argv) LocalFree(argv);
    return out;
}

bool ForwardToRunningInstance(const std::vector<std::wstring>& files) {
    g_instanceLock = CreateMutexW(nullptr, TRUE, L"Local\\Vaporwave.SingleInstance");
    if (!g_instanceLock || GetLastError() != ERROR_ALREADY_EXISTS) return false;  // we are the first
    EnumCtx ctx{GetCurrentProcessId(), nullptr};
    for (int attempt = 0; attempt < 20 && !ctx.found; ++attempt) {  // the first instance may still be starting
        EnumWindows(FindOther, reinterpret_cast<LPARAM>(&ctx));
        if (!ctx.found) Sleep(150);
    }
    if (!ctx.found) return false;  // stale lock: just run normally
    std::wstring joined;
    for (const auto& f : files) {
        joined += f;
        joined += L'\n';
    }
    COPYDATASTRUCT cds{};
    cds.dwData = kForwardTag;
    cds.cbData = (DWORD)((joined.size() + 1) * sizeof(wchar_t));
    cds.lpData = (PVOID)joined.c_str();
    AllowSetForegroundWindow(ASFW_ANY);
    SendMessageW(ctx.found, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cds));
    return true;
}

bool ParseForwardedFiles(LPARAM lp, std::vector<std::string>& utf8Files) {
    auto* cds = reinterpret_cast<COPYDATASTRUCT*>(lp);
    if (!cds || cds->dwData != kForwardTag || !cds->lpData) return false;
    std::wstring all(reinterpret_cast<const wchar_t*>(cds->lpData), cds->cbData / sizeof(wchar_t));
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
    std::wstring exe = ExePath();
    std::wstring cmd = L"\"" + exe + L"\" \"%1\"";
    const std::wstring classes = L"Software\\Classes\\";
    // Nothing to do when the entries already point at this exe.
    if (GetValue(HKEY_CURRENT_USER, classes + kProgId + L"\\shell\\open\\command", nullptr) == cmd) return;

    HKEY u = HKEY_CURRENT_USER;
    SetValue(u, classes + kProgId, nullptr, L"Audio file");
    SetValue(u, classes + kProgId + L"\\DefaultIcon", nullptr, L"\"" + exe + L"\",0");
    SetValue(u, classes + kProgId + L"\\shell\\open", L"FriendlyAppName", L"Vaporwave");
    SetValue(u, classes + kProgId + L"\\shell\\open\\command", nullptr, cmd);

    std::wstring app = classes + L"Applications\\Vaporwave.exe";
    SetValue(u, app, L"FriendlyAppName", L"Vaporwave");
    SetValue(u, app + L"\\shell\\open\\command", nullptr, cmd);
    SetValue(u, app + L"\\DefaultIcon", nullptr, L"\"" + exe + L"\",0");

    std::wstring caps = L"Software\\Vaporwave\\Capabilities";
    SetValue(u, caps, L"ApplicationName", L"Vaporwave");
    SetValue(u, caps, L"ApplicationDescription", L"A music player for your own audio files");
    for (const wchar_t* e : kExts) {
        SetEmptyValue(u, app + L"\\SupportedTypes", e);
        SetValue(u, caps + L"\\FileAssociations", e, kProgId);
        SetEmptyValue(u, classes + e + L"\\OpenWithProgids", kProgId);
    }
    SetValue(u, L"Software\\RegisteredApplications", L"Vaporwave", caps);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    vw::Log("registered file associations for %ls", exe.c_str());
}

void OpenDefaultAppsSettings() {
    RegisterFileAssociations();
    ShellExecuteW(nullptr, L"open", L"ms-settings:defaultapps?registeredAppUser=Vaporwave", nullptr, nullptr,
                  SW_SHOWNORMAL);
}

}  // namespace cr
