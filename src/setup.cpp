// Vortex installer / uninstaller.
// Installs the embedded payload to %ProgramFiles%\Vortex, creates a Start menu
// shortcut and an entry in Settings > Apps. Everything is native Win32.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <cstdio>

using ws = std::wstring;

static const wchar_t* kAppName = L"Vortex";
static const wchar_t* kVersion = L"1.0.0";
static const wchar_t* kPublisher = L"Xryn";
static const wchar_t* kUninstallKey =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Vortex";
static const wchar_t* kPayloadRes = L"APP_PAYLOAD";
static bool g_silent = false;

// ---------------------------------------------------------------- helpers
static ws ModulePath() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return buf;
}

static ws DirName(const ws& p) {
    size_t s = p.find_last_of(L"\\/");
    return (s == ws::npos) ? ws() : p.substr(0, s);
}

static bool FileExists(const ws& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool IsElevated() {
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return false;
    TOKEN_ELEVATION elev{};
    DWORD sz = sizeof(elev);
    BOOL ok = GetTokenInformation(tok, TokenElevation, &elev, sz, &sz);
    CloseHandle(tok);
    return ok && elev.TokenIsElevated;
}

static ws KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &p)) && p) {
        ws out = p;
        CoTaskMemFree(p);
        return out;
    }
    return {};
}

static int Ask(const ws& text, UINT icon, UINT buttons) {
    return MessageBoxW(nullptr, text.c_str(), L"Vortex Setup", buttons | icon | MB_SETFOREGROUND);
}

static int Fail(const ws& text) {
    if (!g_silent)
        MessageBoxW(nullptr, text.c_str(), L"Vortex Setup", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    return 1;
}

static bool RelaunchElevated(const ws& args) {
    ws exe = ModulePath();
    HINSTANCE r = ShellExecuteW(nullptr, L"runas", exe.c_str(),
                                args.empty() ? nullptr : args.c_str(),
                                DirName(exe).c_str(), SW_SHOWNORMAL);
    return (INT_PTR)r > 32;
}

static bool EnsureDir(const ws& dir) {
    int r = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    return r == ERROR_SUCCESS || r == ERROR_ALREADY_EXISTS || r == ERROR_FILE_EXISTS;
}

static bool ExtractPayload(const ws& dest) {
    HRSRC res = FindResourceW(nullptr, kPayloadRes, RT_RCDATA);
    if (!res) return false;
    DWORD size = SizeofResource(nullptr, res);
    HGLOBAL mem = LoadResource(nullptr, res);
    void* data = mem ? LockResource(mem) : nullptr;
    if (!data || size == 0) return false;

    HANDLE f = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(f, data, size, &written, nullptr);
    CloseHandle(f);
    return ok && written == size;
}

static bool MakeShortcut(const ws& lnk, const ws& target, const ws& workDir) {
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&link))) ||
        !link)
        return false;
    link->SetPath(target.c_str());
    link->SetWorkingDirectory(workDir.c_str());
    link->SetDescription(L"Vortex game launcher");
    link->SetIconLocation(target.c_str(), 0);
    link->SetShowCmd(SW_SHOWNORMAL);

    IPersistFile* file = nullptr;
    bool ok = false;
    if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file))) && file) {
        ok = SUCCEEDED(file->Save(lnk.c_str(), TRUE));
        file->Release();
    }
    link->Release();
    return ok;
}

static void RegStr(HKEY key, const wchar_t* name, const ws& value) {
    RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)value.c_str(),
                   (DWORD)((value.size() + 1) * sizeof(wchar_t)));
}

static void RegDword(HKEY key, const wchar_t* name, DWORD value) {
    RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE*)&value, sizeof(value));
}

static bool WriteUninstallEntry(const ws& dir, DWORD sizeKb) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, kUninstallKey, 0, nullptr, 0,
                        KEY_WRITE | KEY_WOW64_64KEY, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    ws exe = dir + L"\\Vortex.exe";
    ws uninstall = dir + L"\\Uninstall.exe";
    RegStr(key, L"DisplayName", L"Vortex");
    RegStr(key, L"DisplayVersion", kVersion);
    RegStr(key, L"Publisher", kPublisher);
    RegStr(key, L"InstallLocation", dir);
    RegStr(key, L"DisplayIcon", exe + L",0");
    RegStr(key, L"UninstallString", L"\"" + uninstall + L"\" /uninstall");
    RegDword(key, L"NoModify", 1);
    RegDword(key, L"NoRepair", 1);
    RegDword(key, L"EstimatedSize", sizeKb);
    RegCloseKey(key);
    return true;
}

// ---------------------------------------------------------------- install
static int DoInstall(const ws& overrideDir, bool silent, bool noLaunch) {
    ws dir = overrideDir.empty() ? (KnownFolder(FOLDERID_ProgramFiles) + L"\\Vortex")
                                 : overrideDir;
    bool present = FileExists(dir + L"\\Vortex.exe");

    ws text = present ? L"Vortex " : L"Install Vortex ";
    text += kVersion;
    text += present ? L" is already installed in:\n\n" : L"\n\nTo:\n\n";
    text += dir;
    text += L"\n\nThis installs the app, adds a Start menu shortcut called \"Vortex\" "
            L"and registers it in Settings > Apps.\n\nContinue?";
    if (!silent && Ask(text, MB_ICONQUESTION, MB_YESNO) != IDYES) return 0;

    if (!EnsureDir(dir))
        return Fail(L"Could not create the install folder:\n\n" + dir +
                    L"\n\nRun the installer as an administrator.");

    ws exe = dir + L"\\Vortex.exe";
    if (!ExtractPayload(exe))
        return Fail(L"Could not write Vortex.exe.\n\nIf Vortex is running, close it and "
                    L"try again.");

    // uninstaller = a copy of this setup
    ws self = ModulePath();
    ws uninstaller = dir + L"\\Uninstall.exe";
    if (_wcsicmp(self.c_str(), uninstaller.c_str()) != 0) {
        CopyFileW(self.c_str(), uninstaller.c_str(), FALSE);
    }

    ws programs = KnownFolder(FOLDERID_CommonPrograms);
    bool shortcutOk =
        !programs.empty() && MakeShortcut(programs + L"\\Vortex.lnk", exe, dir);

    DWORD sizeKb = 0;
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(exe.c_str(), GetFileExInfoStandard, &fad))
        sizeKb = (fad.nFileSizeLow + 1023) / 1024;

    bool regOk = WriteUninstallEntry(dir, sizeKb);

    if (!regOk || !shortcutOk) {
        Fail(L"Vortex was copied to:\n\n" + dir +
             L"\n\nbut the Start menu or uninstall entry could not be created.");
        return 1;
    }

    if (!silent && Ask(L"Vortex " + ws(kVersion) +
                L" is installed.\n\nSearch \"Vortex\" in the Start menu to launch it.\n\n"
                L"Launch Vortex now?",
            MB_ICONINFORMATION, MB_YESNO) == IDYES) {
        ws arg = L"\"" + exe + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), dir.c_str(), SW_SHOWNORMAL);
    }
    if (silent && !noLaunch) {
        ws arg = L"\"" + exe + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), dir.c_str(), SW_SHOWNORMAL);
    }
    return 0;
}

// ---------------------------------------------------------------- uninstall
static int DoUninstall(bool silent) {
    ws self = ModulePath();
    ws dir = DirName(self);

    if (!silent && Ask(L"Remove Vortex from this PC?\n\nThis deletes the app and its Start menu "
            L"shortcut. Your settings and cover cache in %APPDATA%\\Vortex are kept.",
            MB_ICONWARNING, MB_YESNO) != IDYES)
        return 0;

    DeleteFileW((KnownFolder(FOLDERID_CommonPrograms) + L"\\Vortex.lnk").c_str());
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, kUninstallKey);

    DeleteFileW((dir + L"\\Vortex.exe").c_str());

    // collect everything except this executable, then delete
    std::vector<ws> victims;
    WIN32_FIND_DATAW fd{};
    HANDLE find = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (fd.cFileName[0] == L'.') continue;
            ws p = dir + L"\\" + fd.cFileName;
            if (!_wcsicmp(p.c_str(), self.c_str())) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                RemoveDirectoryW(p.c_str());
            else
                victims.push_back(p);
        } while (FindNextFileW(find, &fd));
        FindClose(find);
    }
    for (auto& v : victims) DeleteFileW(v.c_str());

    // move ourselves out of the install dir so it can be removed, then clean up
    wchar_t tmp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp);
    ws moved = ws(tmp) + L"Vortex_uninstall_" + std::to_wstring(GetCurrentProcessId()) + L".exe";
    if (MoveFileW(self.c_str(), moved.c_str())) {
        SetCurrentDirectoryW(tmp);
        for (int i = 0; i < 20 && !RemoveDirectoryW(dir.c_str()); ++i) Sleep(100);
        ws cmdline = L"/c ping 127.0.0.1 -n 3 >nul & del /f /q \"" + moved + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> cl(cmdline.begin(), cmdline.end());
        cl.push_back(0);
        if (CreateProcessW(L"C:\\Windows\\System32\\cmd.exe", cl.data(), nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    } else {
        MoveFileExW(self.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        SetCurrentDirectoryW(tmp);
        for (int i = 0; i < 20 && !RemoveDirectoryW(dir.c_str()); ++i) Sleep(100);
    }

    if (!silent) MessageBoxW(nullptr, L"Vortex has been removed.", L"Vortex Setup",
                MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
    return 0;
}

// ---------------------------------------------------------------- entry point
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<ws> args;
    for (int i = 0; i < argc; ++i) args.emplace_back(argv[i]);
    if (argv) LocalFree(argv);

    ws selfName = ModulePath();
    bool byName = false;
    {
        ws lower = selfName;
        if (lower.size() >= 13) {
            ws tail = lower.substr(lower.size() - 13);
            for (auto& c : tail) c = (wchar_t)towlower(c);
            byName = (tail == L"uninstall.exe");
        }
    }

    bool wantUninstall = byName;
    bool silent = false;
    bool noLaunch = false;
    ws overrideDir;
    bool extractOnly = false;
    ws extractDir;

    for (size_t i = 1; i < args.size(); ++i) {
        ws a = args[i];
        for (auto& c : a) c = (wchar_t)towlower(c);
        if (a == L"/uninstall" || a == L"--uninstall") wantUninstall = true;
        else if (a == L"/s" || a == L"/silent" || a == L"--silent") silent = true;
        else if (a == L"/nolaunch" || a == L"--nolaunch") noLaunch = true;
        else if ((a == L"/dir" || a == L"--dir") && i + 1 < args.size()) overrideDir = args[++i];
        else if ((a == L"/extract" || a == L"--extract") && i + 1 < args.size()) {
            extractOnly = true;
            extractDir = args[++i];
        }
    }

    g_silent = silent;
    if (extractOnly) {
        if (!EnsureDir(extractDir))
            return Fail(L"Could not create:\n\n" + extractDir);
        if (!ExtractPayload(extractDir + L"\\Vortex.exe"))
            return Fail(L"Could not extract the payload.");
        return 0;
    }

    if (wantUninstall) {
        if (!IsElevated()) {
            ws args = L"/uninstall";
            if (silent) args += L" /silent";
            if (!RelaunchElevated(args))
                return Fail(L"Administrator permission is required to remove Vortex.");
            return 0;
        }
        return DoUninstall(silent);
    }

    if (!IsElevated()) {
        ws extra;
        if (silent) extra += L"/silent ";
        if (noLaunch) extra += L"/nolaunch ";
        if (!overrideDir.empty()) extra += L"/dir \"" + overrideDir + L"\"";
        if (!RelaunchElevated(extra))
            return Fail(L"Administrator permission is required to install Vortex.");
        return 0;
    }

    return DoInstall(overrideDir, silent, noLaunch);
}
