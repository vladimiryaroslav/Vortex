#include "common.h"
#include <cstdio>
#include <cwctype>

// ---------------------------------------------------------------- source meta
ws SrcLabel(Src s) {
    switch (s) {
        case Src::Steam:     return L"Steam";
        case Src::Epic:      return L"Epic Games";
        case Src::Gog:       return L"GOG";
        case Src::Riot:      return L"Riot Games";
        case Src::Xbox:      return L"Xbox";
        case Src::EA:        return L"EA";
        case Src::Ubisoft:   return L"Ubisoft";
        case Src::BattleNet: return L"Battle.net";
        case Src::Amazon:    return L"Amazon Games";
        case Src::Manual:    return L"Manual";
        default:             return L"Local";
    }
}

uint32_t SrcColor(Src s) {
    switch (s) {
        case Src::Steam:     return 0xFF66C0F4;
        case Src::Epic:      return 0xFFE4E6F0;
        case Src::Gog:       return 0xFFB26BE3;
        case Src::Riot:      return 0xFFE35D6A;
        case Src::Xbox:      return 0xFF4ED26B;
        case Src::EA:        return 0xFFFF6B5E;
        case Src::Ubisoft:   return 0xFF3DA9FC;
        case Src::BattleNet: return 0xFF4C9AFF;
        case Src::Amazon:    return 0xFFFFB54A;
        default:             return 0xFF9BA1B5;
    }
}

int SrcGroup(Src s) {
    switch (s) {
        case Src::Steam: return 1;
        case Src::Epic:  return 2;
        case Src::Gog:   return 3;
        default:         return 4;
    }
}

// ---------------------------------------------------------------- strings
ws Lower(ws s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

ws Trim(ws s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) ++a;
    while (b > a && iswspace(s[b - 1])) --b;
    return s.substr(a, b - a);
}

bool ContainsNoCase(const ws& hay, const ws& needle) {
    if (needle.empty()) return true;
    ws h = Lower(hay), n = Lower(needle);
    return h.find(n) != ws::npos;
}

bool StartsWithNoCase(const ws& s, const ws& pre) {
    if (s.size() < pre.size()) return false;
    return Lower(s.substr(0, pre.size())) == Lower(pre);
}

bool EndsWithNoCase(const ws& s, const ws& suf) {
    if (s.size() < suf.size()) return false;
    return Lower(s.substr(s.size() - suf.size())) == Lower(suf);
}

ws MakeId(const ws& path) {
    ws s = Lower(path);
    for (auto& c : s) if (c == L'/') c = L'\\';
    while (!s.empty() && s.back() == L'\\') s.pop_back();
    uint64_t h = 1469598103934665603ULL;
    for (wchar_t c : s) {
        h ^= (uint64_t)(uint16_t)c;
        h *= 1099511628211ULL;
    }
    wchar_t buf[32];
    swprintf_s(buf, L"%016llx", (unsigned long long)h);
    return ws(buf);
}

uint32_t Hash32(const ws& s) {
    uint32_t h = 2166136261u;
    for (wchar_t c : s) {
        h ^= (uint32_t)(uint16_t)c;
        h *= 16777619u;
    }
    return h;
}

ws CleanDisplayName(ws s) {
    for (auto& c : s) if (c == L'_') c = L' ';
    // collapse runs of spaces
    ws out;
    out.reserve(s.size());
    bool sp = false;
    for (wchar_t c : s) {
        if (iswspace(c)) {
            if (!sp) out.push_back(L' ');
            sp = true;
        } else {
            out.push_back(c);
            sp = false;
        }
    }
    return Trim(out);
}

ws Utf8ToW(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) return {};
    ws out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n);
    return out;
}

std::string WToUtf8(const ws& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

bool ReadFileBytes(const ws& path, std::string& out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return false; }
    fseek(f, 0, SEEK_SET);
    out.resize((size_t)sz);
    size_t rd = sz ? fread(&out[0], 1, (size_t)sz, f) : 0;
    fclose(f);
    out.resize(rd);
    return true;
}

bool WriteFileBytes(const ws& path, const std::string& data) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") != 0 || !f) return false;
    size_t wr = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), f);
    fclose(f);
    return wr == data.size();
}

std::vector<ws> SplitLines(const ws& text) {
    std::vector<ws> out;
    ws cur;
    for (wchar_t c : text) {
        if (c == L'\n') {
            out.push_back(cur);
            cur.clear();
        } else if (c != L'\r') {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

void HsvToRgb(float h, float s, float v, uint32_t& r, uint32_t& g, uint32_t& b) {
    h = fmodf(h, 1.0f);
    if (h < 0) h += 1.0f;
    float rf = 0, gf = 0, bf = 0;
    int i = (int)(h * 6.0f);
    float fr = h * 6.0f - i;
    float p = v * (1 - s);
    float q = v * (1 - fr * s);
    float t = v * (1 - (1 - fr) * s);
    switch (i % 6) {
        case 0: rf = v; gf = t; bf = p; break;
        case 1: rf = q; gf = v; bf = p; break;
        case 2: rf = p; gf = v; bf = t; break;
        case 3: rf = p; gf = q; bf = v; break;
        case 4: rf = t; gf = p; bf = v; break;
        default: rf = v; gf = p; bf = q; break;
    }
    r = (uint32_t)Clampf(rf * 255.0f + 0.5f, 0, 255);
    g = (uint32_t)Clampf(gf * 255.0f + 0.5f, 0, 255);
    b = (uint32_t)Clampf(bf * 255.0f + 0.5f, 0, 255);
}
