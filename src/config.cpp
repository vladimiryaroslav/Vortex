#include "config.h"

ws DataDir() {
    static ws cached;
    if (!cached.empty()) return cached;
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p)) && p) {
        cached = p;
        CoTaskMemFree(p);
    } else {
        wchar_t buf[MAX_PATH]{};
        GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH);
        cached = buf;
    }
    cached += L"\\Vortex";
    return cached;
}

ws CoversDir() { return DataDir() + L"\\covers"; }
ws ConfigPath() { return DataDir() + L"\\config.ini"; }
ws CachePath() { return DataDir() + L"\\library.cache"; }

void EnsureDirs() {
    std::error_code ec;
    fs::create_directories(DataDir(), ec);
    fs::create_directories(CoversDir(), ec);
}

// ---------------------------------------------------------------- config
void ConfigLoad(Config& c) {
    std::string bytes;
    if (!ReadFileBytes(ConfigPath(), bytes)) return;
    ws text = Utf8ToW(bytes);
    auto lines = SplitLines(text);

    ws section;
    for (auto& raw : lines) {
        ws line = Trim(raw);
        if (line.empty()) continue;
        if (line.size() >= 2 && line.front() == L'[' && line.back() == L']') {
            section = Lower(line.substr(1, line.size() - 2));
            continue;
        }
        if (section == L"window") {
            size_t eq = line.find(L'=');
            if (eq == ws::npos) continue;
            ws k = Lower(Trim(line.substr(0, eq)));
            ws v = Trim(line.substr(eq + 1));
            int n = _wtoi(v.c_str());
            if (k == L"x") c.wx = n;
            else if (k == L"y") c.wy = n;
            else if (k == L"w") c.ww = n;
            else if (k == L"h") c.wh = n;
            else if (k == L"max") c.maxed = n != 0;
            else if (k == L"view") c.view = Clampi(n, 0, 2);
        } else if (section == L"roots") {
            c.roots.push_back(line);
        } else if (section == L"fav") {
            c.favIds.push_back(line);
        } else if (section == L"hidden") {
            size_t t = line.find(L'\t');
            if (t == ws::npos) c.hidden.push_back({line, L"Unknown game"});
            else c.hidden.push_back({line.substr(0, t), line.substr(t + 1)});
        } else if (section == L"manual") {
            size_t t1 = line.find(L'\t');
            if (t1 == ws::npos) continue;
            size_t t2 = line.find(L'\t', t1 + 1);
            if (t2 == ws::npos) continue;
            Config::Manual m;
            m.name = line.substr(0, t1);
            m.exe = line.substr(t1 + 1, t2 - t1 - 1);
            m.dir = line.substr(t2 + 1);
            if (!m.exe.empty()) c.manual.push_back(std::move(m));
        }
    }

    if (c.ww < 900) c.ww = 1400;
    if (c.wh < 600) c.wh = 900;
}

void ConfigSave(const Config& c) {
    ws out = L"[window]\n";
    out += L"x=" + std::to_wstring(c.wx) + L"\n";
    out += L"y=" + std::to_wstring(c.wy) + L"\n";
    out += L"w=" + std::to_wstring(c.ww) + L"\n";
    out += L"h=" + std::to_wstring(c.wh) + L"\n";
    out += L"max=" + ws(c.maxed ? L"1" : L"0") + L"\n";
    out += L"view=" + std::to_wstring(c.view) + L"\n";

    out += L"[roots]\n";
    for (auto& r : c.roots) out += r + L"\n";

    out += L"[fav]\n";
    for (auto& f : c.favIds) out += f + L"\n";

    out += L"[hidden]\n";
    for (auto& h : c.hidden) out += h.first + L"\t" + h.second + L"\n";

    out += L"[manual]\n";
    for (auto& m : c.manual) out += m.name + L"\t" + m.exe + L"\t" + m.dir + L"\n";

    EnsureDirs();
    WriteFileBytes(ConfigPath(), WToUtf8(out));
}

// ---------------------------------------------------------------- library cache
void CacheLoad(std::vector<Game>& g) {
    std::string bytes;
    if (!ReadFileBytes(CachePath(), bytes)) return;
    auto lines = SplitLines(Utf8ToW(bytes));
    for (auto& line : lines) {
        if (line.empty()) continue;
        std::vector<ws> f;
        size_t start = 0;
        while (true) {
            size_t t = line.find(L'\t', start);
            if (t == ws::npos) { f.push_back(line.substr(start)); break; }
            f.push_back(line.substr(start, t - start));
            start = t + 1;
        }
        if (f.size() < 7) continue;
        Game game;
        game.id = f[0];
        game.src = (Src)Clampi(_wtoi(f[1].c_str()), 0, (int)Src::Other);
        game.appId = f[2];
        game.name = f[3];
        game.installDir = f[4];
        game.exePath = f[5];
        game.uri = f[6];
        if (!game.id.empty() && !game.name.empty()) g.push_back(std::move(game));
    }
}

void CacheSave(const std::vector<Game>& g) {
    ws out;
    for (auto& x : g) {
        out += x.id + L"\t" + std::to_wstring((int)x.src) + L"\t" + x.appId + L"\t" +
               x.name + L"\t" + x.installDir + L"\t" + x.exePath + L"\t" + x.uri + L"\n";
    }
    EnsureDirs();
    WriteFileBytes(CachePath(), WToUtf8(out));
}
