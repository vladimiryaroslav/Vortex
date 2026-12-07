#include "app.h"
#include "ui.h"
#include "scanner.h"
#include "covers.h"

#include <cstdio>

static App* g_app = nullptr;

static void SortGames(std::vector<Game>& v) {
    std::sort(v.begin(), v.end(), [](const Game& a, const Game& b) {
        return Lower(a.name) < Lower(b.name);
    });
}

// ================================================================ App
void App::Init() {
    EnsureDirs();
    CoversInit();
    ConfigLoad(cfg);
    CacheLoad(games);

    for (auto& g : games) {
        g.favorite = false;
        for (auto& f : cfg.favIds)
            if (f == g.id) { g.favorite = true; break; }
    }

    // merge manually added games
    for (auto& m : cfg.manual) {
        if (m.exe.empty()) continue;
        ws dir = m.dir.empty() ? fs::path(m.exe).parent_path().wstring() : m.dir;
        ws id = MakeId(dir);
        bool found = false;
        for (auto& g : games)
            if (g.id == id) { found = true; break; }
        if (!found) {
            Game g;
            g.id = id;
            g.name = m.name;
            g.installDir = dir;
            g.exePath = m.exe;
            g.src = Src::Manual;
            games.push_back(g);
        }
    }
    SortGames(games);
    view = (View)Clampi(cfg.view, 0, 2);
    StartScan();
    QueueCovers();
    dirty = true;
}

void App::StartScan() {
    int gen = ++scanGen;
    scanning = true;
    dirty = true;
    std::vector<ws> roots = cfg.roots;
    HWND hw = hwnd;
    std::thread([this, gen, roots, hw]() {
        auto res = scan::Run(roots, &scanGen, gen);
        if (scanGen.load() != gen) return;
        {
            std::lock_guard<std::mutex> lk(mu);
            pending = std::move(res.games);
            pendingXbox = std::move(res.xbox);
            pendingSummary = res.summary;
            pendingGen = gen;
        }
        if (hw) PostMessageW(hw, WM_APP_SCAN_DONE, 0, 0);
    }).detach();
}

void App::ApplyScan(std::vector<Game>&& gs, const ws& sum, std::vector<ws>&& xbox) {
    scanning = false;
    summary = sum;

    xboxGames = std::move(xbox);
    if (xboxGames.empty()) {
        xboxModal = false;
    } else if (xboxGames != xboxShown) {
        xboxModal = true;
    }

    for (auto& m : cfg.manual) {
        if (m.exe.empty()) continue;
        ws dir = m.dir.empty() ? fs::path(m.exe).parent_path().wstring() : m.dir;
        ws id = MakeId(dir);
        bool found = false;
        for (auto& g : gs)
            if (g.id == id) { found = true; break; }
        if (!found) {
            Game g;
            g.id = id;
            g.name = m.name;
            g.installDir = dir;
            g.exePath = m.exe;
            g.src = Src::Manual;
            gs.push_back(g);
        }
    }

    for (auto& g : gs) {
        g.favorite = false;
        for (auto& f : cfg.favIds)
            if (f == g.id) { g.favorite = true; break; }
    }

    SortGames(gs);
    games = std::move(gs);
    lastScan = std::chrono::steady_clock::now();
    selected = -1;
    scroll = 0.0f;
    scrollTarget = 0.0f;
    CacheSave(games);
    QueueCovers();
    ToastMsg(L"Library updated \u2014 " + std::to_wstring(games.size()) + L" games");
    dirty = true;
}

void App::Launch(int idx) {
    if (idx < 0 || idx >= (int)games.size()) return;
    const Game& g = games[(size_t)idx];
    bool ok = false;

    if (!g.uri.empty()) {
        HINSTANCE h = ShellExecuteW(hwnd, L"open", g.uri.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        ok = (INT_PTR)h > 32;
    }
    if (!ok && !g.exePath.empty()) {
        ws dir = g.installDir;
        if (dir.empty()) dir = fs::path(g.exePath).parent_path().wstring();
        ws cmd = L"\"" + g.exePath + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> cl(cmd.begin(), cmd.end());
        cl.push_back(0);
        if (CreateProcessW(g.exePath.c_str(), cl.data(), nullptr, nullptr, FALSE, 0, nullptr,
                           dir.empty() ? nullptr : dir.c_str(), &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            ok = true;
        }
    }
    if (ok) {
        ToastMsg(L"Launching " + g.name);
    } else {
        ToastMsg(L"Couldn't launch " + g.name, true);
        ShowInFolder(idx);
    }
}

void App::ShowInFolder(int idx) {
    if (idx < 0 || idx >= (int)games.size()) return;
    const Game& g = games[(size_t)idx];
    if (!g.exePath.empty()) {
        ws arg = L"/select,\"" + g.exePath + L"\"";
        ShellExecuteW(hwnd, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
    } else if (!g.installDir.empty()) {
        ShellExecuteW(hwnd, L"open", g.installDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

void App::ToggleFavorite(int idx) {
    if (idx < 0 || idx >= (int)games.size()) return;
    Game& g = games[(size_t)idx];
    g.favorite = !g.favorite;
    SaveAll();
    ToastMsg(g.favorite ? L"Added " + g.name + L" to favorites"
                        : L"Removed " + g.name + L" from favorites");
}

void App::HideGame(int idx) {
    if (idx < 0 || idx >= (int)games.size()) return;
    Game& g = games[(size_t)idx];
    cfg.hidden.push_back({g.id, g.name});
    if (selected == idx) selected = -1;
    SaveAll();
    ToastMsg(L"Hidden \u2014 restore it from Settings");
    dirty = true;
}

void App::Unhide(size_t hiddenIdx) {
    if (hiddenIdx >= cfg.hidden.size()) return;
    ws name = cfg.hidden[hiddenIdx].second;
    cfg.hidden.erase(cfg.hidden.begin() + (ptrdiff_t)hiddenIdx);
    SaveAll();
    ToastMsg(L"Restored " + name);
    dirty = true;
}

void App::SaveAll() {
    cfg.favIds.clear();
    for (auto& g : games)
        if (g.favorite) cfg.favIds.push_back(g.id);
    cfg.view = (int)view;
    if (hwnd) {
        WINDOWPLACEMENT wp{};
        wp.length = sizeof(wp);
        if (GetWindowPlacement(hwnd, &wp)) {
            cfg.maxed = (wp.showCmd == SW_SHOWMAXIMIZED);
            RECT r = wp.rcNormalPosition;
            UINT dpi = GetDpiForWindow(hwnd);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            cfg.wx = (int)(r.left / s);
            cfg.wy = (int)(r.top / s);
            cfg.ww = (int)((r.right - r.left) / s);
            cfg.wh = (int)((r.bottom - r.top) / s);
        }
    }
    ConfigSave(cfg);
    CacheSave(games);
}

void App::ToastMsg(const ws& text, bool err) {
    toastText = text;
    toastErr = err;
    toastT = 3.4f;
    dirty = true;
}

int App::IdxById(const ws& id) const {
    for (int i = 0; i < (int)games.size(); ++i)
        if (games[(size_t)i].id == id) return i;
    return -1;
}

bool App::IsHidden(const ws& id) const {
    for (auto& h : cfg.hidden)
        if (h.first == id) return true;
    return false;
}

void App::SetView(int v) {
    view = (View)Clampi(v, 0, 2);
    scroll = 0.0f;
    scrollTarget = 0.0f;
    searchFocus = false;
    dirty = true;
}

void App::QueueCovers() {
    CoversInit();
    for (auto& g : games) {
        if (g.src != Src::Steam || g.appId.empty()) continue;
        ws base = L"https://cdn.cloudflare.steamstatic.com/steam/apps/" + g.appId;
        CoversQueue(g.id, base + L"/library_600x900.jpg", base + L"/header.jpg");
    }
}

void App::AddManualGame(const ws& name, const ws& exe) {
    ws dir = fs::path(exe).parent_path().wstring();
    ws id = MakeId(dir);
    for (auto& g : games) {
        if (g.id == id) {
            ToastMsg(L"Already in your library");
            return;
        }
    }
    Game g;
    g.id = id;
    g.name = name;
    g.installDir = dir;
    g.exePath = exe;
    g.src = Src::Manual;
    games.push_back(g);
    SortGames(games);
    cfg.manual.push_back({name, exe, dir});
    SaveAll();
    ToastMsg(L"Added " + name);
    dirty = true;
}

// ================================================================ scan CLI
static int RunScanCli(const wchar_t* cmd) {
    (void)cmd;
    Config cfg;
    ConfigLoad(cfg);
    auto res = scan::Run(cfg.roots, nullptr, 0);

    ws report;
    report += L"Vortex scan report\n";
    report += L"games: " + std::to_wstring(res.games.size()) + L"\n";
    report += L"summary: " + res.summary + L"\n\n";
    for (auto& g : res.games) {
        report += L"[" + SrcLabel(g.src) + L"] " + g.name + L"\n";
        report += L"    dir: " + g.installDir + L"\n";
        if (!g.exePath.empty()) report += L"    exe: " + g.exePath + L"\n";
        if (!g.uri.empty()) report += L"    uri: " + g.uri + L"\n";
        report += L"    id:  " + g.id + L"\n\n";
    }

    EnsureDirs();
    WriteFileBytes(DataDir() + L"\\scan-report.txt", WToUtf8(report));
    WriteFileBytes(L"vortex-scan.txt", WToUtf8(report));

    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        wprintf(L"\n");
        for (auto& g : res.games)
            wprintf(L"  [%-10ls] %-46ls %ls\n", SrcLabel(g.src).c_str(), g.name.c_str(),
                    g.installDir.c_str());
        wprintf(L"\n  %zu games found. Report: vortex-scan.txt\n\n", res.games.size());
        fflush(stdout);
        FreeConsole();
    }
    return 0;
}

// ================================================================ window
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    App* a = g_app;
    switch (msg) {
        case WM_NCCALCSIZE: {
            if (wp) {
                if (IsZoomed(hwnd)) {
                    auto* p = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
                    MONITORINFO mi{};
                    mi.cbSize = sizeof(mi);
                    if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi))
                        p->rgrc[0] = mi.rcWork;
                }
                return 0;
            }
            break;
        }
        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            RECT wr{};
            GetWindowRect(hwnd, &wr);
            UINT dpi = GetDpiForWindow(hwnd);
            int bx = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
                     GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            bool maxed = IsZoomed(hwnd) != 0;
            if (!maxed) {
                bool L = pt.x < wr.left + bx, Rr = pt.x >= wr.right - bx;
                bool T = pt.y < wr.top + bx, B = pt.y >= wr.bottom - bx;
                if (T && L) return HTTOPLEFT;
                if (T && Rr) return HTTOPRIGHT;
                if (B && L) return HTBOTTOMLEFT;
                if (B && Rr) return HTBOTTOMRIGHT;
                if (L) return HTLEFT;
                if (Rr) return HTRIGHT;
                if (T) return HTTOP;
                if (B) return HTBOTTOM;
            }
            POINT cp = pt;
            ScreenToClient(hwnd, &cp);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            if (a && a->hwnd == hwnd && UIInCaption(*a, cp.x / s, cp.y / s)) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            UINT dpi = GetDpiForWindow(hwnd);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            mmi->ptMinTrackSize.x = (LONG)(1060.0f * s);
            mmi->ptMinTrackSize.y = (LONG)(700.0f * s);
            return 0;
        }
        case WM_NCACTIVATE:
            // never let the system paint the non-client frame: that 1px
            // highlight flashing on focus is the "white outline" artifact
            return TRUE;
        case WM_NCPAINT:
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            if (a) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                if (rc.right > 0 && rc.bottom > 0) {
                    UINT dpi = GetDpiForWindow(hwnd);
                    float s = (dpi > 0 ? dpi : 96) / 96.0f;
                    a->W = rc.right / s;
                    a->H = rc.bottom / s;
                    if (a->r.Ensure(hwnd, rc.right, rc.bottom)) {
                        a->r.Begin(C(theme::bg));
                        UIDraw(*a);
                        if (!a->r.End()) InvalidateRect(hwnd, nullptr, FALSE);
                    }
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_DPICHANGED: {
            RECT* r = reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            if (a) {
                a->r.DropTarget();
                a->dirty = true;
            }
            return 0;
        }
        case WM_SIZE:
            if (a) a->dirty = true;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_TIMER: {
            static ULONGLONG last = GetTickCount64();
            ULONGLONG now = GetTickCount64();
            float dt = (float)(now - last) / 1000.0f;
            last = now;
            if (dt > 0.10f) dt = 0.10f;
            if (dt <= 0.0f) dt = 0.016f;
            if (a && UITick(*a, dt)) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (!a) break;
            if (!a->mouseTracking) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                a->mouseTracking = true;
            }
            UINT dpi = GetDpiForWindow(hwnd);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            UIMouseMove(*a, GET_X_LPARAM(lp) / s, GET_Y_LPARAM(lp) / s);
            SetCursor(a->cursorHand ? LoadCursorW(nullptr, IDC_HAND)
                                    : LoadCursorW(nullptr, IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            if (a) {
                a->mouseTracking = false;
                a->mouseX = -300.0f;
                a->mouseY = -300.0f;
                a->hoverCard = -1;
                a->cursorHand = false;
                a->dirty = true;
            }
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT && a && a->cursorHand) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN: {
            if (!a) break;
            SetFocus(hwnd);
            UINT dpi = GetDpiForWindow(hwnd);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            UIMouseDown(*a, GET_X_LPARAM(lp) / s, GET_Y_LPARAM(lp) / s, false);
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            if (!a) break;
            UINT dpi = GetDpiForWindow(hwnd);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            float x = GET_X_LPARAM(lp) / s;
            float y = GET_Y_LPARAM(lp) / s;
            for (auto& c : a->hits.cards) {
                if (InRect(c.first, x, y)) {
                    a->Launch(c.second);
                    break;
                }
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            if (!a) break;
            UINT dpi = GetDpiForWindow(hwnd);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            UIMouseDown(*a, GET_X_LPARAM(lp) / s, GET_Y_LPARAM(lp) / s, true);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (!a) break;
            POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &p);
            UINT dpi = GetDpiForWindow(hwnd);
            float s = (dpi > 0 ? dpi : 96) / 96.0f;
            UIWheel(*a, p.x / s, p.y / s, GET_WHEEL_DELTA_WPARAM(wp));
            return 0;
        }
        case WM_KEYDOWN: {
            if (!a) break;
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (UIKey(*a, (int)wp, ctrl, shift)) return 0;
            break;
        }
        case WM_CHAR: {
            if (!a) break;
            if (UIChar(*a, (wchar_t)wp)) return 0;
            break;
        }
        case WM_APP_SCAN_DONE: {
            if (!a) break;
            std::vector<Game> gs;
            std::vector<ws> xbox;
            ws sum;
            int gen = 0;
            {
                std::lock_guard<std::mutex> lk(a->mu);
                gs = std::move(a->pending);
                a->pending.clear();
                xbox = std::move(a->pendingXbox);
                a->pendingXbox.clear();
                sum = a->pendingSummary;
                gen = a->pendingGen;
            }
            if (gen == a->scanGen.load()) a->ApplyScan(std::move(gs), sum, std::move(xbox));
            else a->scanning = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CLOSE:
            if (a) a->SaveAll();
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int) {
    if (lpCmdLine && (wcsstr(lpCmdLine, L"--scan") || wcsstr(lpCmdLine, L"-scan")))
        return RunScanCli(lpCmdLine);

    auto setCtx = (BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT))GetProcAddress(
        GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (setCtx) setCtx((DPI_AWARENESS_CONTEXT)-4); // PER_MONITOR_AWARE_V2

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // one library, one window: focus the existing instance instead of starting
    // a second (the installer can race the Start menu shortcut)
    HANDLE instanceMutex = CreateMutexW(nullptr, FALSE, L"Local\\Vortex.SingleInstance");
    if (instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND prev = FindWindowW(L"VortexMain", nullptr)) {
            if (IsIconic(prev)) ShowWindow(prev, SW_RESTORE);
            SetForegroundWindow(prev);
        }
        return 0;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0,
                                 LR_DEFAULTSIZE | LR_SHARED);
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"VortexMain";
    if (!RegisterClassExW(&wc)) return 1;

    Config pre;
    ConfigLoad(pre);
    UINT dpi = GetDpiForSystem();
    float s = (dpi > 0 ? dpi : 96) / 96.0f;
    int w = (int)(pre.ww * s), h = (int)(pre.wh * s);
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    if (w > (work.right - work.left) - 80) w = (work.right - work.left) - 80;
    if (h > (work.bottom - work.top) - 80) h = (work.bottom - work.top) - 80;
    int x = pre.wx >= 0 ? (int)(pre.wx * s) : work.left + ((work.right - work.left) - w) / 2;
    int y = pre.wy >= 0 ? (int)(pre.wy * s) : work.top + ((work.bottom - work.top) - h) / 2;
    if (x < work.left - 60) x = work.left + 40;
    if (y < work.top - 60) y = work.top + 40;

    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"VortexMain", L"Vortex",
                                WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX |
                                    WS_SYSMENU | WS_CLIPCHILDREN,
                                x, y, w, h, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;

    App* app = new App();
    app->hwnd = hwnd;
    g_app = app;

    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /*USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    int corner = 2; // round
    DwmSetWindowAttribute(hwnd, 33 /*WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));
    DWORD borderNone = 0xFFFFFFFE; // DWMWA_COLOR_NONE
    DwmSetWindowAttribute(hwnd, 34 /*BORDER_COLOR*/, &borderNone, sizeof(borderNone));

    if (!app->r.Init()) {
        MessageBoxW(nullptr, L"Direct2D / DirectWrite initialisation failed.", L"Vortex",
                    MB_ICONERROR);
        return 1;
    }

    app->Init();

    ShowWindow(hwnd, pre.maxed ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    SetFocus(hwnd);
    SetTimer(hwnd, 1, 16, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CoUninitialize();
    return 0;
}
