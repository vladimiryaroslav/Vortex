#include "scanner.h"
#include <climits>
#include <cwctype>

namespace {

// ---------------------------------------------------------------- small parsers
ws QuoteAfter(const ws& t, size_t pos) {
    size_t a = t.find(L'"', pos);
    if (a == ws::npos) return {};
    ws out;
    size_t b = a + 1;
    while (b < t.size()) {
        wchar_t c = t[b];
        if (c == L'\\' && b + 1 < t.size()) {
            out.push_back(c);
            out.push_back(t[b + 1]);
            b += 2;
            continue;
        }
        if (c == L'"') break;
        out.push_back(c);
        ++b;
    }
    return out;
}

ws Unescape(const ws& s) {
    ws o;
    o.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'\\' && i + 1 < s.size()) {
            wchar_t n = s[i + 1];
            if (n == L'\\') { o.push_back(L'\\'); ++i; }
            else if (n == L'"') { o.push_back(L'"'); ++i; }
            else if (n == L'/') { o.push_back(L'/'); ++i; }
            else if (n == L'n') { o.push_back(L'\n'); ++i; }
            else if (n == L't') { o.push_back(L'\t'); ++i; }
            else if (n == L'r') { o.push_back(L'\r'); ++i; }
            else if (n == L'u' && i + 5 < s.size()) {
                unsigned v = 0;
                bool ok = true;
                for (int k = 1; k <= 4; ++k) {
                    wchar_t c = s[i + (size_t)k];
                    v <<= 4;
                    if (c >= L'0' && c <= L'9') v += (unsigned)(c - L'0');
                    else if (c >= L'a' && c <= L'f') v += (unsigned)(c - L'a' + 10);
                    else if (c >= L'A' && c <= L'F') v += (unsigned)(c - L'A' + 10);
                    else { ok = false; break; }
                }
                if (ok) o.push_back((wchar_t)v);
                i += 5;
            } else {
                o.push_back(n);
                ++i;
            }
        } else {
            o.push_back(s[i]);
        }
    }
    return o;
}

ws AcfValue(const ws& t, const wchar_t* key) {
    ws needle = ws(L"\"") + key + L"\"";
    size_t p = t.find(needle);
    if (p == ws::npos) return {};
    return Unescape(QuoteAfter(t, p + needle.size()));
}

ws JsonStr(const ws& t, const wchar_t* key) {
    ws needle = ws(L"\"") + key + L"\"";
    size_t p = t.find(needle);
    if (p == ws::npos) return {};
    size_t colon = t.find(L':', p + needle.size());
    if (colon == ws::npos) return {};
    return Unescape(QuoteAfter(t, colon + 1));
}

// ---------------------------------------------------------------- registry
ws RegStr(HKEY root, const ws& sub, const wchar_t* name, REGSAM sam = 0) {
    HKEY k = nullptr;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | sam, &k) != ERROR_SUCCESS) return {};
    wchar_t buf[32768]{};
    DWORD sz = (DWORD)sizeof(buf) - sizeof(wchar_t);
    DWORD type = 0;
    ws out;
    if (RegQueryValueExW(k, name, nullptr, &type, (LPBYTE)buf, &sz) == ERROR_SUCCESS) {
        if (type == REG_SZ || type == REG_EXPAND_SZ) {
            buf[sz / sizeof(wchar_t)] = 0;
            out = buf;
        }
    }
    RegCloseKey(k);
    if (type == REG_EXPAND_SZ && !out.empty()) {
        wchar_t ex[32768]{};
        DWORD n = ExpandEnvironmentStringsW(out.c_str(), ex, 32768);
        if (n > 0 && n < 32768) out = ex;
    }
    return out;
}

std::vector<ws> RegSubkeys(HKEY root, const ws& sub, REGSAM sam = 0) {
    std::vector<ws> out;
    HKEY k = nullptr;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | sam, &k) != ERROR_SUCCESS) return out;
    for (DWORD i = 0;; ++i) {
        wchar_t name[512]{};
        DWORD len = 512;
        LONG r = RegEnumKeyExW(k, i, name, &len, nullptr, nullptr, nullptr, nullptr);
        if (r != ERROR_SUCCESS) break;
        out.push_back(ws(name, len));
    }
    RegCloseKey(k);
    return out;
}

ws RegDefault(HKEY root, const ws& sub, REGSAM sam = 0) {
    HKEY k = nullptr;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | sam, &k) != ERROR_SUCCESS) return {};
    wchar_t buf[32768]{};
    DWORD sz = (DWORD)sizeof(buf) - sizeof(wchar_t);
    DWORD type = 0;
    ws out;
    if (RegQueryValueExW(k, nullptr, nullptr, &type, (LPBYTE)buf, &sz) == ERROR_SUCCESS) {
        if (type == REG_SZ || type == REG_EXPAND_SZ) {
            buf[sz / sizeof(wchar_t)] = 0;
            out = buf;
        }
    }
    RegCloseKey(k);
    return out;
}

// ---------------------------------------------------------------- helpers
bool IsDir(const ws& p) {
    std::error_code ec;
    return fs::is_directory(p, ec) && !ec;
}

bool SkipDirName(const ws& n) {
    static const wchar_t* skip[] = {
        L"redist", L"redistributable", L"redistributables", L"_commonredist", L"support",
        L"crashhandler", L"crashreport", L"crashpad", L"dotnet", L"directx", L"vcredist",
        L"installers", L"installer", L"tools", L"engine", L"sdk", L"docs", L"documentation",
        L"eula", L"locales", L"localization", L"thirdparty", L"third_party"
    };
    ws l = Lower(n);
    if (l.rfind(L"__", 0) == 0) return true;
    for (auto s : skip)
        if (l.find(s) != ws::npos) return true;
    return false;
}

bool JunkGameFolder(const ws& n) {
    ws l = Lower(n);
    static const wchar_t* junk[] = {
        L"steamapps", L"common", L"steamworks shared", L"steam controller configs",
        L"steam library", L"steamlibrary", L"directx", L"vcredist", L"dotnet",
        L"windowsapps", L"system volume information", L"$recycle.bin",
        L"epic games launcher", L"gog galaxy", L"riot client", L"battle.net",
        L"ubisoft game launcher", L"ea desktop", L"origin"
    };
    for (auto j : junk)
        if (l == j) return true;
    if (l.find(L"redistribut") != ws::npos) return true;
    return false;
}

bool SteamJunk(const ws& installdir) {
    ws l = Lower(installdir);
    static const wchar_t* junk[] = {
        L"steamworks common redistributables", L"steamworks shared", L"steam controller configs",
        L"steam linux runtime", L"proton", L"steamvr"
    };
    for (auto j : junk)
        if (l == j) return true;
    if (l.find(L"redistribut") != ws::npos) return true;
    return false;
}

// ---------------------------------------------------------------- exe discovery
struct Cand {
    fs::path path;
    uint64_t size = 0;
    int depth = 0;
};

void CollectExes(const fs::path& dir, int depth, std::vector<Cand>& out, int& budget) {
    if (depth > 4 || budget <= 0) return;
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    if (ec) return;
    for (auto end = fs::directory_iterator(); it != end; it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (--budget <= 0) return;
        std::error_code e2;
        const fs::path& p = it->path();
        if (it->is_directory(e2)) {
            if (SkipDirName(p.filename().wstring())) continue;
            CollectExes(p, depth + 1, out, budget);
        } else if (it->is_regular_file(e2)) {
            if (Lower(p.extension().wstring()) == L".exe") {
                uint64_t sz = it->file_size(e2);
                if (e2) sz = 0;
                out.push_back({p, sz, depth});
            }
        }
    }
}

ws NormName(const ws& s) {
    ws o;
    for (wchar_t c : s)
        if (iswalnum(c)) o.push_back((wchar_t)towlower(c));
    return o;
}

long long ScoreExe(const Cand& c, const fs::path& gameDir) {
    ws stem = Lower(c.path.stem().wstring());
    ws dirName = Lower(gameDir.filename().wstring());
    long long s = 12;

    double mb = (double)c.size / (1024.0 * 1024.0);
    if (mb > 0.05) s += (long long)Clampf((float)(log2(mb) * 5.0 + 8.0), 0.0f, 30.0f);
    if (c.depth == 0) s += 34;
    else if (c.depth == 1) s += 18;
    else s += 6;

    ws fn = NormName(dirName), sn = NormName(stem);
    if (!fn.empty() && !sn.empty()) {
        if (sn == fn) s += 85;
        else if (sn.find(fn) != ws::npos || fn.find(sn) != ws::npos) s += 45;
    }
    // token match: "HITMAN3" vs "HITMAN - World of Assassination"
    if (!sn.empty()) {
        ws tok;
        for (size_t i = 0; i <= dirName.size(); ++i) {
            wchar_t c = (i < dirName.size()) ? dirName[i] : L' ';
            if (iswalnum(c)) {
                tok.push_back(c);
            } else {
                if (tok.size() >= 4 && sn.find(tok) != ws::npos) {
                    s += 32;
                    break;
                }
                tok.clear();
            }
        }
    }
    if (stem.find(L"shipping") != ws::npos) s += 14;
    if (stem.find(L"win64") != ws::npos) s += 4;

    static const wchar_t* bad[] = {
        L"unins", L"setup", L"crash", L"report", L"updat", L"patch", L"helper",
        L"service", L"benchmark", L"diagnos", L"vcredist", L"dotnet", L"redist",
        L"install", L"eula", L"readme", L"editor", L"tool", L"launcher",
        L"config", L"settings", L"cleanup", L"register", L"activation",
        L"vconsole", L"console", L"deploy", L"manager", L"node", L"cli"
    };
    for (auto b : bad)
        if (stem.find(b) != ws::npos) s -= 150;
    if (c.size > 0 && c.size < 60 * 1024) s -= 70;
    return s;
}

ws FindBestExe(const ws& gameDir, long long* outScore) {
    std::vector<Cand> cands;
    int budget = 8000;
    CollectExes(fs::path(gameDir), 0, cands, budget);
    const Cand* best = nullptr;
    long long bs = LLONG_MIN;
    for (auto& c : cands) {
        long long s = ScoreExe(c, fs::path(gameDir));
        if (s > bs) { bs = s; best = &c; }
    }
    if (outScore) *outScore = bs;
    if (!best || bs < 25) return {};
    return best->path.wstring();
}

bool LooksLikeXboxGame(const ws& dir) {
    std::error_code ec;
    if (fs::exists(dir + L"\\AppxManifest.xml", ec)) return true;
    if (fs::exists(dir + L"\\Content\\AppxManifest.xml", ec)) return true;
    if (fs::exists(dir + L"\\MicrosoftGame.config", ec)) return true;
    return !FindBestExe(dir, nullptr).empty();
}

// ---------------------------------------------------------------- collection
int SrcPriority(Src s) {
    switch (s) {
        case Src::Steam: return 6;
        case Src::Epic:  return 6;
        case Src::Gog:   return 6;
        case Src::EA:    return 4;
        case Src::Ubisoft: return 4;
        case Src::Riot:  return 4;
        case Src::Xbox:  return 3;
        case Src::BattleNet: return 4;
        case Src::Amazon: return 4;
        case Src::Manual: return 3;
        default: return 1;
    }
}

struct Collector {
    std::vector<Game> games;
    std::unordered_map<ws, int> byPath;

    void Add(Game g) {
        if (g.installDir.empty() || g.name.empty()) return;
        ws key = Lower(g.installDir);
        while (!key.empty() && (key.back() == L'\\' || key.back() == L'/')) key.pop_back();
        auto it = byPath.find(key);
        if (it == byPath.end()) {
            g.id = MakeId(g.installDir);
            byPath[key] = (int)games.size();
            games.push_back(std::move(g));
            return;
        }
        Game& e = games[(size_t)it->second];
        if (SrcPriority(g.src) > SrcPriority(e.src)) {
            ws oldExe = e.exePath;
            bool oldFav = e.favorite;
            e = std::move(g);
            e.id = MakeId(e.installDir);
            if (e.exePath.empty()) e.exePath = oldExe;
            e.favorite = oldFav;
        } else {
            if (e.exePath.empty()) e.exePath = g.exePath;
            if (e.appId.empty()) e.appId = g.appId;
            if (e.uri.empty()) e.uri = g.uri;
            if (e.name.empty()) e.name = g.name;
        }
    }
};

// ---------------------------------------------------------------- launcher scans
Src SrcFromText(const ws& s) {
    ws l = Lower(s);
    if (l.find(L"epic") != ws::npos) return Src::Epic;
    if (l.find(L"gog") != ws::npos) return Src::Gog;
    if (l.find(L"riot") != ws::npos) return Src::Riot;
    if (l.find(L"xbox") != ws::npos) return Src::Xbox;
    if (l.find(L"origin") != ws::npos) return Src::EA;
    if (l.find(L"ea games") != ws::npos) return Src::EA;
    if (l.find(L"ubisoft") != ws::npos) return Src::Ubisoft;
    if (l.find(L"battle.net") != ws::npos) return Src::BattleNet;
    if (l.find(L"amazon") != ws::npos) return Src::Amazon;
    return Src::Other;
}

struct Root {
    ws path;
    Src src = Src::Other;
};

void ScanSteam(Collector& col, const std::atomic<int>* gen, int myGen) {
    ws steamPath = RegStr(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
    if (steamPath.empty())
        steamPath = RegStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
    if (steamPath.empty())
        steamPath = RegStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath");
    if (steamPath.empty()) return;
    for (auto& c : steamPath)
        if (c == L'/') c = L'\\';

    std::vector<ws> libs{steamPath};
    for (const wchar_t* rel : {L"\\steamapps\\libraryfolders.vdf", L"\\config\\libraryfolders.vdf"}) {
        std::string bytes;
        if (!ReadFileBytes(steamPath + rel, bytes)) continue;
        ws text = Utf8ToW(bytes);
        size_t pos = 0;
        for (;;) {
            size_t p = text.find(L"\"path\"", pos);
            if (p == ws::npos) break;
            ws v = Unescape(QuoteAfter(text, p + 6));
            if (!v.empty()) {
                for (auto& c : v)
                    if (c == L'/') c = L'\\';
                libs.push_back(v);
            }
            pos = p + 6;
        }
    }

    std::vector<ws> uniq;
    for (auto& l : libs) {
        bool dup = false;
        for (auto& u : uniq)
            if (Lower(u) == Lower(l)) { dup = true; break; }
        if (!dup) uniq.push_back(l);
    }

    for (auto& lib : uniq) {
        if (gen && gen->load() != myGen) return;
        ws apps = lib + L"\\steamapps";
        ws common = apps + L"\\common";
        if (!IsDir(apps) || !IsDir(common)) continue;

        std::unordered_map<ws, std::pair<ws, ws>> man; // installdir -> (appid,name)
        std::error_code ec;
        fs::directory_iterator it(apps, fs::directory_options::skip_permission_denied, ec);
        if (!ec) {
            for (auto end = fs::directory_iterator(); it != end; it.increment(ec)) {
                if (ec) { ec.clear(); continue; }
                ws fn = it->path().filename().wstring();
                if (!StartsWithNoCase(fn, L"appmanifest_") || !EndsWithNoCase(fn, L".acf"))
                    continue;
                std::string bytes;
                if (!ReadFileBytes(it->path().wstring(), bytes)) continue;
                ws text = Utf8ToW(bytes);
                ws name = AcfValue(text, L"name");
                ws idir = AcfValue(text, L"installdir");
                ws appid = AcfValue(text, L"appid");
                if (appid.empty() && fn.size() > 16) {
                    ws t = fn.substr(12, fn.size() - 16);
                    if (!t.empty() && t.find_first_not_of(L"0123456789") == ws::npos)
                        appid = t;
                }
                if (!idir.empty()) man[Lower(idir)] = {appid, name};
            }
        }

        std::error_code ec2;
        fs::directory_iterator cit(common, fs::directory_options::skip_permission_denied, ec2);
        if (ec2) continue;
        for (auto end = fs::directory_iterator(); cit != end; cit.increment(ec2)) {
            if (gen && gen->load() != myGen) return;
            if (ec2) { ec2.clear(); continue; }
            std::error_code e3;
            if (!cit->is_directory(e3)) continue;
            ws folder = cit->path().filename().wstring();
            if (SteamJunk(folder)) continue;

            auto mi = man.find(Lower(folder));
            ws appid, name = folder;
            if (mi != man.end()) {
                appid = mi->second.first;
                if (!mi->second.second.empty()) name = mi->second.second;
            }
            if (SteamJunk(name)) continue;
            Game g;
            g.name = name;
            g.installDir = cit->path().wstring();
            g.src = Src::Steam;
            g.appId = appid;
            if (!appid.empty()) g.uri = L"steam://rungameid/" + appid;
            g.exePath = FindBestExe(g.installDir, nullptr);
            if (g.exePath.empty() && appid.empty()) continue;
            col.Add(std::move(g));
        }
    }
}

void ScanEpic(Collector& col, const std::atomic<int>* gen, int myGen) {
    ws dir = L"C:\\ProgramData\\Epic\\EpicGamesLauncher\\Data\\Manifests";
    if (!IsDir(dir)) return;
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    if (ec) return;
    for (auto end = fs::directory_iterator(); it != end; it.increment(ec)) {
        if (gen && gen->load() != myGen) return;
        if (ec) { ec.clear(); continue; }
        if (!EndsWithNoCase(it->path().filename().wstring(), L".item")) continue;
        std::string bytes;
        if (!ReadFileBytes(it->path().wstring(), bytes)) continue;
        ws t = Utf8ToW(bytes);
        ws name = JsonStr(t, L"DisplayName");
        ws loc = JsonStr(t, L"InstallLocation");
        ws app = JsonStr(t, L"AppName");
        ws exe = JsonStr(t, L"LaunchExecutable");
        if (name.empty() || loc.empty() || !IsDir(loc)) continue;
        if (Lower(name) == L"unreal engine") continue;

        Game g;
        g.name = name;
        g.installDir = loc;
        g.src = Src::Epic;
        g.appId = app;
        if (!app.empty())
            g.uri = L"com.epicgames.launcher://apps/" + app + L"?action=launch&silent=true";
        if (!exe.empty()) {
            for (auto& c : exe)
                if (c == L'/') c = L'\\';
            ws p = loc;
            if (!p.empty() && p.back() != L'\\') p += L'\\';
            p += exe;
            std::error_code e2;
            if (fs::exists(p, e2)) g.exePath = p;
        }
        if (g.exePath.empty()) g.exePath = FindBestExe(loc, nullptr);
        col.Add(std::move(g));
    }
}

void ScanGog(Collector& col) {
    for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}) {
        for (auto key : {L"SOFTWARE\\WOW6432Node\\GOG.com\\Games", L"SOFTWARE\\GOG.com\\Games"}) {
            ws k = key;
            for (auto& sub : RegSubkeys(root, k)) {
                ws full = k + L"\\" + sub;
                ws dep = RegStr(root, full, L"dependsOn");
                if (!dep.empty()) continue;
                ws path = RegStr(root, full, L"path");
                ws nm = RegStr(root, full, L"gameName");
                ws gid = RegStr(root, full, L"gameID");
                if (path.empty() || !IsDir(path)) continue;
                Game g;
                g.name = nm.empty() ? CleanDisplayName(sub) : nm;
                g.installDir = path;
                g.src = Src::Gog;
                g.appId = gid.empty() ? sub : gid;
                g.exePath = FindBestExe(path, nullptr);
                col.Add(std::move(g));
            }
        }
    }
}

void ScanUbisoft(Collector& col) {
    for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}) {
        ws key = L"SOFTWARE\\WOW6432Node\\Ubisoft\\Launcher\\Installs";
        for (auto& sub : RegSubkeys(root, key)) {
            ws full = key + L"\\" + sub;
            ws dir = RegStr(root, full, L"InstallDir");
            if (dir.empty()) dir = RegStr(root, full, L"Install Dir");
            if (dir.empty() || !IsDir(dir)) continue;
            Game g;
            g.name = CleanDisplayName(fs::path(dir).filename().wstring());
            g.installDir = dir;
            g.src = Src::Ubisoft;
            g.appId = sub;
            g.exePath = FindBestExe(dir, nullptr);
            col.Add(std::move(g));
        }
    }
}

void ScanEA(Collector& col) {
    for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}) {
        for (auto key : {L"SOFTWARE\\WOW6432Node\\Origin Games", L"SOFTWARE\\Origin Games",
                         L"SOFTWARE\\WOW6432Node\\Electronic Arts\\EA Games",
                         L"SOFTWARE\\Electronic Arts\\EA Games"}) {
            ws k = key;
            for (auto& sub : RegSubkeys(root, k)) {
                ws full = k + L"\\" + sub;
                ws dir = RegStr(root, full, L"Install Dir");
                if (dir.empty()) dir = RegStr(root, full, L"InstallDir");
                if (dir.empty()) dir = RegStr(root, full, L"InstallLocation");
                if (dir.empty()) dir = RegDefault(root, full);
                if (dir.empty() || !IsDir(dir)) continue;
                Game g;
                g.name = CleanDisplayName(sub);
                g.installDir = dir;
                g.src = Src::EA;
                g.exePath = FindBestExe(dir, nullptr);
                col.Add(std::move(g));
            }
        }
    }
}

// ---------------------------------------------------------------- drive scan
std::vector<Root> BuildRoots(const std::vector<ws>& extra) {
    std::vector<Root> out;
    DWORD drives = GetLogicalDrives();
    const wchar_t* names[] = {
        L"Games", L"Game", L"SteamLibrary", L"Steam", L"Epic Games", L"EpicGames",
        L"GOG Games", L"GOGGames", L"Riot Games", L"XboxGames", L"Xbox Games",
        L"EA Games", L"Origin Games", L"Ubisoft Games", L"Ubisoft", L"Amazon Games",
        L"Battle.net"
    };
    for (int i = 0; i < 26; ++i) {
        if (!(drives & (1u << i))) continue;
        ws base = ws(1, (wchar_t)(L'A' + i)) + L":\\";
        if (GetDriveTypeW(base.c_str()) != DRIVE_FIXED) continue;

        for (auto n : names) {
            ws p = base + n;
            if (IsDir(p)) out.push_back({p, SrcFromText(n)});
        }
        for (auto pf : {L"Program Files", L"Program Files (x86)"}) {
            ws p = base + pf;
            if (!IsDir(p)) continue;
            const wchar_t* subs[] = {
                L"Epic Games", L"GOG Galaxy\\Games", L"Steam\\steamapps\\common",
                L"SteamLibrary\\steamapps\\common", L"EA Games", L"Origin Games",
                L"Ubisoft\\Ubisoft Game Launcher\\games",
                L"Ubisoft Game Launcher\\games", L"Amazon Games"
            };
            for (auto s : subs) {
                ws q = p + L"\\" + s;
                if (IsDir(q)) out.push_back({q, SrcFromText(s)});
            }
        }
    }
    for (auto& e : extra)
        if (IsDir(e)) out.push_back({e, SrcFromText(e)});

    // dedupe roots
    std::vector<Root> uniq;
    for (auto& r : out) {
        bool dup = false;
        for (auto& u : uniq)
            if (Lower(u.path) == Lower(r.path)) { dup = true; break; }
        if (!dup) uniq.push_back(r);
    }
    return uniq;
}

void ScanRoot(const Root& root, Collector& col, const std::atomic<int>* gen, int myGen,
              std::vector<ws>& xbox) {
    std::error_code ec;
    fs::directory_iterator it(root.path, fs::directory_options::skip_permission_denied, ec);
    if (ec) return;
    for (auto end = fs::directory_iterator(); it != end; it.increment(ec)) {
        if (gen && gen->load() != myGen) return;
        if (ec) { ec.clear(); continue; }
        std::error_code e2;
        if (!it->is_directory(e2)) continue;
        ws name = it->path().filename().wstring();
        if (JunkGameFolder(name)) continue;
        DWORD attr = GetFileAttributesW(it->path().c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_HIDDEN)) continue;

        if (root.src == Src::Xbox) {
            if (LooksLikeXboxGame(it->path().wstring())) {
                ws clean = CleanDisplayName(name);
                bool dup = false;
                for (auto& x : xbox)
                    if (Lower(x) == Lower(clean)) { dup = true; break; }
                if (!dup) xbox.push_back(clean);
            }
            continue;
        }

        ws exe = FindBestExe(it->path().wstring(), nullptr);
        if (exe.empty()) continue;

        Game g;
        g.name = CleanDisplayName(name);
        g.installDir = it->path().wstring();
        g.exePath = exe;
        g.src = root.src;

        ws appidFile = g.installDir + L"\\steam_appid.txt";
        std::string ab;
        if (ReadFileBytes(appidFile, ab)) {
            ws a = Trim(Utf8ToW(ab));
            if (!a.empty() && a.size() < 12 && a.find_first_not_of(L"0123456789") == ws::npos) {
                g.appId = a;
                g.src = Src::Steam;
                g.uri = L"steam://rungameid/" + a;
            }
        }
        col.Add(std::move(g));
    }
}

} // namespace

namespace scan {

Result Run(const std::vector<ws>& extraRoots, const std::atomic<int>* gen, int myGen) {
    Collector col;
    ScanSteam(col, gen, myGen);
    if (!gen || gen->load() == myGen) ScanEpic(col, gen, myGen);
    if (!gen || gen->load() == myGen) ScanGog(col);
    if (!gen || gen->load() == myGen) ScanUbisoft(col);
    if (!gen || gen->load() == myGen) ScanEA(col);

    auto roots = BuildRoots(extraRoots);
    std::vector<ws> xbox;
    for (auto& r : roots) {
        if (gen && gen->load() != myGen) break;
        ScanRoot(r, col, gen, myGen, xbox);
    }

    std::sort(col.games.begin(), col.games.end(), [](const Game& a, const Game& b) {
        return Lower(a.name) < Lower(b.name);
    });

    Result res;
    res.games = std::move(col.games);
    res.xbox = std::move(xbox);

    int steam = 0, epic = 0, gog = 0, other = 0;
    for (auto& g : res.games) {
        switch (g.src) {
            case Src::Steam: ++steam; break;
            case Src::Epic: ++epic; break;
            case Src::Gog: ++gog; break;
            default: ++other; break;
        }
    }
    std::vector<ws> parts;
    if (steam) parts.push_back(std::to_wstring(steam) + L" Steam");
    if (epic) parts.push_back(std::to_wstring(epic) + L" Epic");
    if (gog) parts.push_back(std::to_wstring(gog) + L" GOG");
    if (other) parts.push_back(std::to_wstring(other) + L" local");
    ws sum;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) sum += L" \u00B7 ";
        sum += parts[i];
    }
    res.summary = sum;
    return res;
}

} // namespace scan

