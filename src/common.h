// Vortex — native game launcher for Windows.
// C++17 / Win32 / Direct2D. Zero third-party dependencies.
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <dwrite_2.h>
#include <wincodec.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <dwmapi.h>

#include <string>
#include <vector>
#include <deque>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <thread>
#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <chrono>
#include <cstdlib>

using ws = std::wstring;
namespace fs = std::filesystem;

// ---------------------------------------------------------------- geometry
inline D2D1_COLOR_F C(uint32_t argb, float mul = 1.0f) {
    D2D1_COLOR_F c;
    c.a = ((argb >> 24) & 0xFF) / 255.0f * mul;
    c.r = ((argb >> 16) & 0xFF) / 255.0f;
    c.g = ((argb >> 8) & 0xFF) / 255.0f;
    c.b = (argb & 0xFF) / 255.0f;
    return c;
}
inline D2D1_RECT_F R(float l, float t, float r, float b) {
    D2D1_RECT_F rc{l, t, r, b};
    return rc;
}
inline float RW(const D2D1_RECT_F& rc) { return rc.right - rc.left; }
inline float RH(const D2D1_RECT_F& rc) { return rc.bottom - rc.top; }
inline D2D1_RECT_F Inflate(D2D1_RECT_F rc, float d) {
    rc.left -= d; rc.top -= d; rc.right += d; rc.bottom += d;
    return rc;
}
inline bool InRect(const D2D1_RECT_F& rc, float x, float y) {
    return x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom;
}
inline float Clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline int Clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }

// ---------------------------------------------------------------- palette
namespace theme {
constexpr uint32_t bg          = 0xFF0C0D11;
constexpr uint32_t bgTop       = 0xFF101218;
constexpr uint32_t sidebar     = 0xFF0E1015;
constexpr uint32_t surface     = 0xFF161922;
constexpr uint32_t surface2    = 0xFF1D212C;
constexpr uint32_t surface3    = 0xFF262B39;
constexpr uint32_t menuBg      = 0xFF1A1E28;
constexpr uint32_t border      = 0x14FFFFFF;
constexpr uint32_t borderStrong= 0x2AFFFFFF;
constexpr uint32_t text        = 0xFFF3F4F8;
constexpr uint32_t textDim     = 0xFF9BA1B5;
constexpr uint32_t textMute    = 0xFF666D82;
constexpr uint32_t accent      = 0xFF7B5CFF;
constexpr uint32_t accent2     = 0xFFA08CFF;
constexpr uint32_t accentSoft  = 0x337B5CFF;
constexpr uint32_t green       = 0xFF3DDC97;
constexpr uint32_t amber       = 0xFFFFB54A;
constexpr uint32_t red         = 0xFFFF5470;
}

// ---------------------------------------------------------------- model
enum class Src : int {
    Steam = 0, Epic, Gog, Riot, Xbox, EA, Ubisoft, BattleNet, Amazon, Manual, Other
};

struct Game {
    ws id;
    ws name;
    ws installDir;
    ws exePath;
    ws appId;
    ws uri;
    Src src = Src::Other;
    bool favorite = false;
};

ws SrcLabel(Src s);
uint32_t SrcColor(Src s);
int SrcGroup(Src s);   // 0=All 1=Steam 2=Epic 3=GOG 4=Other

// ---------------------------------------------------------------- strings / paths
ws Lower(ws s);
ws Trim(ws s);
bool ContainsNoCase(const ws& hay, const ws& needle);
bool StartsWithNoCase(const ws& s, const ws& pre);
bool EndsWithNoCase(const ws& s, const ws& suf);
ws MakeId(const ws& path);
uint32_t Hash32(const ws& s);
ws CleanDisplayName(ws s);
ws Utf8ToW(const std::string& s);
std::string WToUtf8(const ws& s);
bool ReadFileBytes(const ws& path, std::string& out);
bool WriteFileBytes(const ws& path, const std::string& data);
std::vector<ws> SplitLines(const ws& text);
void HsvToRgb(float h, float s, float v, uint32_t& r, uint32_t& g, uint32_t& b);
