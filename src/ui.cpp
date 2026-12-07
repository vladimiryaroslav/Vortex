#include "ui.h"
#include "covers.h"
#include <cwctype>

// Segoe MDL2 Assets glyphs
#define G_SEARCH   L"\uE721"
#define G_PLAY     L"\uE768"
#define G_REFRESH  L"\uE72C"
#define G_SETTINGS L"\uE713"
#define G_STAR     L"\uE734"
#define G_STARF    L"\uE735"
#define G_FOLDER   L"\uE8B7"
#define G_ADD      L"\uE710"
#define G_REMOVE   L"\uE738"
#define G_CLOSE    L"\uE8BB"
#define G_MIN      L"\uE921"
#define G_MAX      L"\uE922"
#define G_RESTORE  L"\uE923"
#define G_LIBRARY  L"\uE8F1"
#define G_GAME     L"\uE7FC"
#define G_CANCEL   L"\uE711"
#define G_PICTURE  L"\uE8B9"

static const float SIDEBAR = 222.0f;
static const float TOPBAR = 76.0f;
static const float STATUS = 30.0f;
static const float PAD = 32.0f;
static const float CARDW = 180.0f;
static const float COVERH = 270.0f;
static const float GAP = 18.0f;
static const float CHIPH = 34.0f;

// ---------------------------------------------------------------- helpers
static bool HiddenCheck(const App& a, const ws& id) {
    for (auto& h : a.cfg.hidden)
        if (h.first == id) return true;
    return false;
}

static int CountGroup(const App& a, int grp) {
    int n = 0;
    for (auto& g : a.games) {
        if (HiddenCheck(a, g.id)) continue;
        if (grp == 0 || SrcGroup(g.src) == grp) ++n;
    }
    return n;
}

static void SpinnerDot(Renderer& r, float cx, float cy, float t, float radius = 9.0f) {
    for (int i = 0; i < 8; ++i) {
        float ang = t + (float)i * 0.7853982f;
        float x = cx + cosf(ang) * radius;
        float y = cy + sinf(ang) * radius;
        float al = 0.12f + 0.88f * ((float)i / 7.0f);
        r.Circle(x, y, 1.7f, C(theme::accent2, al));
    }
}

// Real platform artwork, bundled as resources; any installed launcher icon is
// used only as a fallback, and local games get the Windows folder icon.
static const wchar_t* SrcResource(Src src) {
    switch (src) {
        case Src::Steam: return L"steam_icon";
        case Src::Epic: return L"epic_icon";
        case Src::Gog: return L"gog_icon";
        case Src::EA: return L"ea_icon";
        case Src::Ubisoft: return L"ubisoft_icon";
        case Src::Riot: return L"riot_icon";
        case Src::BattleNet: return L"battlenet_icon";
        case Src::Amazon: return L"amazon_icon";
        default: return nullptr;
    }
}

static void StoreIcon(Renderer& r, Src src, D2D1_RECT_F rc) {
    float s = (RW(rc) < RH(rc)) ? RW(rc) : RH(rc);
    float cx = (rc.left + rc.right) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;

    if (src == Src::Xbox) {
        // not supported, but still flagged with the Xbox mark
        r.StrokeCircle(cx, cy, s * 0.42f, C(SrcColor(src)), s * 0.09f);
        r.Line(cx - s * 0.17f, cy - s * 0.17f, cx + s * 0.17f, cy + s * 0.17f, C(SrcColor(src)),
               s * 0.10f);
        r.Line(cx + s * 0.17f, cy - s * 0.17f, cx - s * 0.17f, cy + s * 0.17f, C(SrcColor(src)),
               s * 0.10f);
        return;
    }

    if (src == Src::Other || src == Src::Manual) {
        if (ID2D1Bitmap* ex = r.ExplorerIcon()) {
            r.DrawBitmapFit(ex, rc);
            return;
        }
        r.Icon(G_FOLDER, r.icSm, rc, C(theme::textDim));
        return;
    }

    if (const wchar_t* res = SrcResource(src)) {
        if (ID2D1Bitmap* b = r.ResourceIcon(res)) {
            r.DrawBitmapFit(b, rc);
            return;
        }
    }
    if (ID2D1Bitmap* b = r.PlatformIcon(src)) {
        r.DrawBitmapFit(b, rc);
        return;
    }
    r.Icon(G_FOLDER, r.icSm, rc, C(theme::textDim));
}

static void Btn(Renderer& r, D2D1_RECT_F rc, const wchar_t* icon, const ws& label,
                bool primary, bool hover, bool enabled = true) {
    uint32_t textColor = enabled ? (primary ? 0xFFFFFFFF : theme::text) : theme::textMute;
    if (primary) {
        if (enabled) {
            r.PushRoundClip(rc, 9.0f);
            r.HGrad(rc, hover ? 0xFF8F73FF : 0xFF7B5CFF, hover ? 0xFF6F52FF : 0xFF5E41D8);
            r.PopClip();
        } else {
            r.FillRound(rc, 9.0f, C(0xFF2A2F3D));
        }
    } else {
        if (hover) r.FillRound(rc, 9.0f, C(theme::surface3, 0.95f));
        else r.FillRound(rc, 9.0f, C(theme::surface2, 0.55f));
        r.StrokeRound(rc, 9.0f, C(theme::borderStrong), 1.0f);
    }
    float tw = label.empty() ? 0.0f : r.Measure(label, r.fLabel);
    float iw = icon ? 16.0f : 0.0f;
    float gap = (icon && tw > 0.0f) ? 8.0f : 0.0f;
    float total = iw + gap + tw;
    float x = rc.left + (RW(rc) - total) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;
    if (icon) {
        r.Icon(icon, r.ic, R(x, cy - 9.0f, x + 16.0f, cy + 9.0f), C(textColor));
        x += 16.0f + gap;
    }
    if (tw > 0.0f)
        r.Text(label, r.fLabel, R(x, rc.top, x + tw + 2.0f, rc.bottom), C(textColor),
               DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

static void SectionTitle(Renderer& r, float x, float y, float w, const ws& title) {
    r.FillRound(R(x, y + 5.0f, x + 3.0f, y + 23.0f), 1.5f, C(theme::accent));
    r.Text(title, r.fH2, R(x + 13.0f, y, x + w, y + 28.0f), C(theme::text),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

// ---------------------------------------------------------------- dialogs
static bool PickFolder(HWND owner, ws& out) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg)
        return false;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dlg->SetTitle(L"Choose a folder to scan for games");
    bool ok = false;
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR p = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                out = p;
                CoTaskMemFree(p);
                ok = true;
            }
            item->Release();
        }
    }
    dlg->Release();
    return ok;
}

static bool PickFile(HWND owner, const wchar_t* title, const wchar_t* pattern, ws& out) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg)
        return false;
    COMDLG_FILTERSPEC filter{pattern, pattern};
    dlg->SetFileTypes(1, &filter);
    dlg->SetTitle(title);
    bool ok = false;
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR p = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                out = p;
                CoTaskMemFree(p);
                ok = true;
            }
            item->Release();
        }
    }
    dlg->Release();
    return ok;
}

static void SetCoverDialog(App& a, int gid) {
    if (gid < 0 || gid >= (int)a.games.size()) return;
    ws img;
    if (!PickFile(a.hwnd, L"Choose cover art", L"*.jpg;*.jpeg;*.png", img)) return;
    EnsureDirs();
    const Game& g = a.games[(size_t)gid];
    ws dest = CoversDir() + L"\\" + g.id + L".jpg";
    std::error_code ec;
    fs::remove(CoversDir() + L"\\" + g.id + L".png", ec);
    fs::remove(CoversDir() + L"\\" + g.id + L".jpg.missing", ec);
    if (CopyFileW(img.c_str(), dest.c_str(), FALSE)) {
        a.r.ForgetCover(g.id);
        a.ToastMsg(L"Cover updated");
    } else {
        a.ToastMsg(L"Could not copy that image", true);
    }
}

static void AddGameDialog(App& a) {
    ws exe;
    if (!PickFile(a.hwnd, L"Choose the game executable", L"*.exe", exe)) return;
    fs::path p(exe);
    ws name = CleanDisplayName(p.stem().wstring());
    if (name.empty()) name = L"Unnamed game";
    a.AddManualGame(name, exe);
}

// ---------------------------------------------------------------- filtering
void UIBuildVisible(App& a) {
    a.visible.clear();
    ws q = Lower(a.query);
    for (int i = 0; i < (int)a.games.size(); ++i) {
        const Game& g = a.games[(size_t)i];
        if (HiddenCheck(a, g.id)) continue;
        if (a.view == View::Favorites && !g.favorite) continue;
        if (a.filter != 0 && SrcGroup(g.src) != a.filter) continue;
        if (!q.empty()) {
            if (!ContainsNoCase(g.name, q) && !ContainsNoCase(g.installDir, q) &&
                !ContainsNoCase(SrcLabel(g.src), q))
                continue;
        }
        a.visible.push_back(i);
    }
    if (a.selected >= 0) {
        bool found = false;
        for (int v : a.visible)
            if (v == a.selected) { found = true; break; }
        if (!found) a.selected = -1;
    }
}

// ---------------------------------------------------------------- sidebar
static void DrawSidebar(App& a) {
    Renderer& r = a.r;
    float H = a.H;

    r.Fill(R(0, 0, SIDEBAR, H), C(theme::sidebar));
    r.Fill(R(SIDEBAR - 1, 0, SIDEBAR, H), C(theme::border));

    D2D1_RECT_F tile = R(20, 22, 54, 56);
    r.PushRoundClip(tile, 10.0f);
    r.HGrad(tile, 0xFF8F73FF, 0xFF5B3FE0);
    r.PopClip();
    r.Text(L"V", r.fLogo, tile, C(0xFFFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER,
           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Text(L"Vortex", r.fLogo, R(64, 20, 214, 42), C(theme::text),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Text(L"GAME LAUNCHER", r.fTinyTrack ? r.fTinyTrack : r.fTiny, R(65, 42, 214, 58),
           C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    struct NavDef { const wchar_t* icon; const wchar_t* label; View view; };
    NavDef navs[3] = {
        {G_LIBRARY, L"Library", View::Library},
        {G_STARF, L"Favorites", View::Favorites},
        {G_SETTINGS, L"Settings", View::Settings},
    };
    float ny = 88.0f;
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F rc = R(14, ny, SIDEBAR - 14, ny + 42);
        bool active = (a.view == navs[i].view);
        bool hov = InRect(rc, a.mouseX, a.mouseY);
        if (active) {
            r.FillRound(rc, 10.0f, C(theme::accentSoft));
            r.FillRound(R(rc.left, rc.top + 12, rc.left + 3, rc.bottom - 12), 1.5f,
                        C(theme::accent));
        } else if (hov) {
            r.FillRound(rc, 10.0f, C(0xFFFFFF, 0.04f));
        }
        r.Icon(navs[i].icon, r.ic, R(rc.left + 14, rc.top + 11, rc.left + 30, rc.top + 31),
               C(active ? theme::accent2 : theme::textDim));
        r.Text(navs[i].label, r.fLabel, R(rc.left + 40, rc.top, rc.right - 10, rc.bottom),
               C(active ? theme::text : theme::textDim), DWRITE_TEXT_ALIGNMENT_LEADING,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (navs[i].view == View::Library) a.hits.navLib = rc;
        else if (navs[i].view == View::Favorites) a.hits.navFav = rc;
        else a.hits.navSet = rc;
        ny += 46.0f;
    }

    if (H > 620.0f) {
        float sy = 246.0f;
        r.Text(L"STORES", r.fTinyTrack ? r.fTinyTrack : r.fTiny, R(24, sy, 200, sy + 16),
               C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        sy += 24.0f;
        struct SrcRow { int grp; Src src; const wchar_t* label; bool all; };
        SrcRow rows[5] = {
            {0, Src::Other, L"All games", true},
            {1, Src::Steam, L"Steam", false},
            {2, Src::Epic, L"Epic Games", false},
            {3, Src::Gog, L"GOG", false},
            {4, Src::Other, L"Other", false},
        };
        for (int i = 0; i < 5; ++i) {
            D2D1_RECT_F rc = R(14, sy, SIDEBAR - 14, sy + 32);
            bool active = (a.filter == rows[i].grp);
            bool hov = InRect(rc, a.mouseX, a.mouseY);
            if (active) r.FillRound(rc, 8.0f, C(theme::surface2, 0.95f));
            else if (hov) r.FillRound(rc, 8.0f, C(0xFFFFFF, 0.03f));
            D2D1_RECT_F ir = R(rc.left + 12, rc.top + 8, rc.left + 28, rc.top + 24);
            if (rows[i].all) {
                r.Icon(G_LIBRARY, r.icSm, ir, C(active ? theme::accent2 : theme::textDim));
            } else {
                StoreIcon(r, rows[i].src, ir);
            }
            r.Text(rows[i].label, r.fBody, R(rc.left + 34, rc.top, rc.right - 40, rc.bottom),
                   C(active ? theme::text : theme::textDim), DWRITE_TEXT_ALIGNMENT_LEADING,
                   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            r.Text(std::to_wstring(CountGroup(a, rows[i].grp)), r.fTiny,
                   R(rc.right - 34, rc.top, rc.right - 12, rc.bottom), C(theme::textMute),
                   DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            a.hits.sources.push_back({rc, rows[i].grp});
            sy += 33.0f;
        }
    }

    D2D1_RECT_F card = R(14, H - 100, SIDEBAR - 14, H - 20);
    r.FillRound(card, 12.0f, C(theme::surface, 0.92f));
    r.StrokeRound(card, 12.0f, C(theme::border), 1.0f);
    if (a.scanning) SpinnerDot(r, card.left + 26, card.top + 27, a.spin, 8.0f);
    else r.Circle(card.left + 26, card.top + 27, 4.0f, C(theme::green));
    r.Text(a.scanning ? L"Scanning drives" : L"Library ready", r.fLabel,
           R(card.left + 44, card.top + 12, card.right - 10, card.top + 42), C(theme::text),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    ws line2 = std::to_wstring(a.games.size()) + L" games found";
    r.Text(line2, r.fTiny, R(card.left + 14, card.top + 44, card.right - 10, card.top + 64),
           C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

// ---------------------------------------------------------------- topbar
static void DrawTopbar(App& a) {
    Renderer& r = a.r;
    float W = a.W;
    r.Fill(R(SIDEBAR, 0, W, TOPBAR), C(theme::bgTop));
    r.Fill(R(SIDEBAR, TOPBAR - 1, W, TOPBAR), C(theme::border));

    const wchar_t* titles[3] = {L"Library", L"Favorites", L"Settings"};
    float tx = SIDEBAR + PAD;
    r.Text(titles[(int)a.view], r.fTitle, R(tx, 10, tx + 360, 42), C(theme::text),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    ws sub;
    if (a.view == View::Settings) sub = L"Scanning, stores and storage";
    else if (!a.query.empty()) sub = std::to_wstring(a.visible.size()) + L" matches";
    else sub = std::to_wstring(a.visible.size()) + L" games in your library";
    r.Text(sub, r.fSmall, R(tx + 1, 42, tx + 380, 64), C(theme::textMute),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    // window buttons
    float bw = 44.0f, bh = 32.0f, by = 10.0f;
    float closeX = W - 12 - bw;
    float maxX = closeX - bw - 2;
    float minX = maxX - bw - 2;
    a.hits.bClose = R(closeX, by, closeX + bw, by + bh);
    a.hits.bMax = R(maxX, by, maxX + bw, by + bh);
    a.hits.bMin = R(minX, by, minX + bw, by + bh);

    bool hc = InRect(a.hits.bClose, a.mouseX, a.mouseY);
    if (hc) r.FillRound(a.hits.bClose, 7.0f, C(0xFFE5484D));
    r.Icon(G_CLOSE, r.ic, a.hits.bClose, C(hc ? 0xFFFFFFFF : theme::textDim));

    bool hm = InRect(a.hits.bMax, a.mouseX, a.mouseY);
    if (hm) r.FillRound(a.hits.bMax, 7.0f, C(0xFFFFFF, 0.07f));
    r.Icon(IsZoomed(a.hwnd) ? G_RESTORE : G_MAX, r.ic, a.hits.bMax,
           C(hm ? theme::text : theme::textDim));

    bool hn = InRect(a.hits.bMin, a.mouseX, a.mouseY);
    if (hn) r.FillRound(a.hits.bMin, 7.0f, C(0xFFFFFF, 0.07f));
    r.Icon(G_MIN, r.ic, a.hits.bMin, C(hn ? theme::text : theme::textDim));

    // scan
    float scanW = 112.0f, sy = 19.0f, sh = 38.0f;
    float scanX = minX - 14 - scanW;
    a.hits.scan = R(scanX, sy, scanX + scanW, sy + sh);
    if (a.scanning) {
        r.FillRound(a.hits.scan, 9.0f, C(theme::surface2, 0.85f));
        SpinnerDot(r, a.hits.scan.left + 27, sy + sh * 0.5f, a.spin, 7.0f);
        r.Text(L"Scanning", r.fLabel,
               R(a.hits.scan.left + 42, sy, a.hits.scan.right - 4, sy + sh), C(theme::textDim),
               DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    } else {
        Btn(r, a.hits.scan, G_REFRESH, L"Scan", true, InRect(a.hits.scan, a.mouseX, a.mouseY));
    }

    // search
    float searchW = Clampf(W * 0.25f, 260.0f, 330.0f);
    float searchX = scanX - 12 - searchW;
    if (searchX < tx + 220.0f) searchX = tx + 220.0f;
    a.hits.search = R(searchX, sy, searchX + searchW, sy + sh);

    D2D1_RECT_F s = a.hits.search;
    bool focus = a.searchFocus;
    r.FillRound(s, 10.0f, C(focus ? theme::surface2 : theme::surface, focus ? 0.95f : 0.75f));
    uint32_t borderCol =
        focus ? theme::accent : (InRect(s, a.mouseX, a.mouseY) ? theme::borderStrong : theme::border);
    r.StrokeRound(s, 10.0f, C(borderCol), focus ? 1.5f : 1.0f);
    r.Icon(G_SEARCH, r.ic, R(s.left + 12, s.top + 9, s.left + 28, s.top + 29),
           C(focus ? theme::text : theme::textMute));

    float textX = s.left + 36.0f;
    float textR = s.right - (a.query.empty() ? 12.0f : 36.0f);
    if (a.query.empty()) {
        r.Text(L"Search games", r.fBody, R(textX, s.top, textR, s.bottom), C(theme::textMute),
               DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    } else {
        if (focus) {
            ws prefix = a.query.substr(0, std::min(a.caret, a.query.size()));
            float cw = r.Measure(prefix, r.fBody);
            float caretX = textX + cw;
            if (caretX > textR - 2) caretX = textR - 2;
            if (a.caretOn)
                r.Fill(R(caretX, s.top + 11, caretX + 1.5f, s.bottom - 11), C(theme::accent));
        }
        r.PushRoundClip(R(textX, s.top, textR, s.bottom), 0.0f);
        r.Text(a.query, r.fBody, R(textX, s.top, textR, s.bottom), C(theme::text),
               DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        r.PopClip();
    }
    if (!a.query.empty()) {
        D2D1_RECT_F xr = R(s.right - 30, s.top + 8, s.right - 6, s.bottom - 8);
        a.hits.searchClear = xr;
        bool xh = InRect(xr, a.mouseX, a.mouseY);
        if (xh) r.FillRound(xr, 6.0f, C(0xFFFFFF, 0.07f));
        r.Icon(G_CANCEL, r.ic, xr, C(xh ? theme::text : theme::textMute));
    }
}

// ---------------------------------------------------------------- cards
static void DrawCard(App& a, int gi, D2D1_RECT_F rc) {
    Renderer& r = a.r;
    if (gi < 0 || gi >= (int)a.games.size()) return;
    const Game& g = a.games[(size_t)gi];

    float hv = (a.hoverCard == gi) ? a.hoverT : 0.0f;
    float lift = 6.0f * hv;
    D2D1_RECT_F cover = R(rc.left, rc.top - lift, rc.right, rc.top + COVERH - lift);

    if (hv > 0.01f) {
        D2D1_RECT_F sh =
            Inflate(R(cover.left + 2, cover.top + 10, cover.right - 2, cover.bottom + 12), 2.0f);
        r.FillRound(sh, 16.0f, C(0x000000, 0.5f * hv));
    }

    r.FillRound(cover, 13.0f, C(theme::surface2));
    ID2D1Bitmap* bmp = r.Cover(g.id);
    if (bmp) {
        r.DrawCoverImg(bmp, cover, 13.0f);
    } else {
        uint32_t h = Hash32(g.name);
        uint32_t r1, g1, b1, r2, g2, b2;
        float hue = (float)(h % 360u) / 360.0f;
        HsvToRgb(hue, 0.52f, 0.30f, r1, g1, b1);
        HsvToRgb(fmodf(hue + 0.10f, 1.0f), 0.55f, 0.16f, r2, g2, b2);
        uint32_t col1 = 0xFF000000u | (r1 << 16) | (g1 << 8) | b1;
        uint32_t col2 = 0xFF000000u | (r2 << 16) | (g2 << 8) | b2;
        r.PushRoundClip(cover, 13.0f);
        r.VGrad(cover, col1, col2);
        r.PopClip();
        ws letter;
        for (wchar_t c : g.name)
            if (iswalnum(c)) { letter = ws(1, (wchar_t)towupper(c)); break; }
        r.Text(letter, r.fHero, cover, C(0xFFFFFF, 0.12f), DWRITE_TEXT_ALIGNMENT_CENTER,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    // bottom scrim + overlay text
    r.PushRoundClip(cover, 13.0f);
    r.VGrad(R(cover.left, cover.bottom - 118.0f, cover.right, cover.bottom), 0x00000000,
            0xE0000000);
    r.PopClip();

    // platform badge (top-left)
    D2D1_RECT_F badge = R(cover.left + 10, cover.top + 10, cover.left + 38, cover.top + 38);
    r.FillRound(badge, 8.0f, C(0x000000, 0.55f));
    StoreIcon(r, g.src, R(badge.left + 6, badge.top + 6, badge.right - 6, badge.bottom - 6));

    // favorite star (top-right)
    if (g.favorite) {
        D2D1_RECT_F fp = R(cover.right - 34, cover.top + 10, cover.right - 10, cover.top + 34);
        r.FillRound(fp, 8.0f, C(0x000000, 0.55f));
        r.Icon(G_STARF, r.icSm, fp, C(theme::amber));
    }

    // hover overlay
    if (hv > 0.01f) {
        r.FillRound(cover, 13.0f, C(0x000000, 0.30f * hv));
        float cx = (cover.left + cover.right) * 0.5f;
        float cy = (cover.top + cover.bottom) * 0.5f;
        r.Circle(cx, cy, 27.0f * hv, C(theme::accent, 0.97f * hv));
        r.Icon(G_PLAY, r.icLg, R(cx - 14, cy - 14, cx + 14, cy + 14), C(0xFFFFFFFF, hv));
    }

    bool sel = (a.selected == gi);
    uint32_t bc = sel ? theme::accent : theme::border;
    float balpha = sel ? 0.95f : (0.55f + 0.45f * hv);
    r.StrokeRound(cover, 13.0f, C(bc, balpha), sel ? 2.0f : 1.0f);
    if (sel) r.StrokeRound(Inflate(cover, 2.5f), 16.0f, C(theme::accent, 0.22f), 2.0f);

    // name + store, on the cover
    r.Text(g.name, r.fLabel, R(cover.left + 12, cover.bottom - 40, cover.right - 12,
                              cover.bottom - 20),
           C(theme::text), DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    D2D1_RECT_F si = R(cover.left + 12, cover.bottom - 19, cover.left + 26, cover.bottom - 5);
    StoreIcon(r, g.src, si);
    r.Text(SrcLabel(g.src), r.fTiny, R(cover.left + 30, cover.bottom - 20, cover.right - 10,
                                      cover.bottom - 4),
           C(theme::textDim), DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

// ---------------------------------------------------------------- library view
static void EmptyState(App& a, D2D1_RECT_F area) {
    Renderer& r = a.r;
    float cx = (area.left + area.right) * 0.5f;
    float cy = (area.top + area.bottom) * 0.5f - 24.0f;

    ws title, body;
    const wchar_t* icon = G_GAME;
    bool showButtons = false;

    if (a.scanning) {
        SpinnerDot(r, cx, cy - 96.0f, a.spin, 12.0f);
        title = L"Scanning your drives";
        body = L"Looking for Steam, Epic, GOG and local game folders...";
    } else if (!a.query.empty()) {
        icon = G_SEARCH;
        title = L"No matches";
        body = L"Nothing in your library matches \"" + a.query + L"\".";
    } else if (a.games.empty()) {
        title = L"No games found";
        body = L"Vortex checks common launcher folders on every fixed drive. Add a folder that holds your games.";
        showButtons = true;
    } else {
        title = L"Nothing here";
        body = L"No games match this filter.";
    }

    if (a.scanning) {
        r.Text(title, r.fH2, R(cx - 280, cy - 52, cx + 280, cy - 18), C(theme::text),
               DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    } else {
        D2D1_RECT_F tile = R(cx - 42, cy - 118, cx + 42, cy - 34);
        r.FillRound(tile, 20.0f, C(theme::surface, 0.9f));
        r.StrokeRound(tile, 20.0f, C(theme::border), 1.0f);
        r.Icon(icon, r.icXl, tile, C(theme::textMute));
        r.Text(title, r.fH2, R(cx - 280, cy - 18, cx + 280, cy + 14), C(theme::text),
               DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    r.TextW(body, r.fSmall, R(cx - 300, cy + 18, cx + 300, cy + 60), C(theme::textDim),
            DWRITE_TEXT_ALIGNMENT_CENTER);

    if (showButtons) {
        float bh = 38.0f, by = cy + 82.0f;
        a.hits.emptyAdd = R(cx - 162, by, cx - 8, by + bh);
        a.hits.emptyScan = R(cx + 8, by, cx + 148, by + bh);
        Btn(r, a.hits.emptyAdd, G_ADD, L"Add folder", true,
            InRect(a.hits.emptyAdd, a.mouseX, a.mouseY));
        Btn(r, a.hits.emptyScan, G_REFRESH, L"Scan again", false,
            InRect(a.hits.emptyScan, a.mouseX, a.mouseY));
    }
}

static void DrawLibrary(App& a) {
    Renderer& r = a.r;
    float x = SIDEBAR + PAD;
    float y = TOPBAR + 18.0f;

    const wchar_t* labels[5] = {L"All", L"Steam", L"Epic", L"GOG", L"Other"};
    const Src chipSrc[5] = {Src::Other, Src::Steam, Src::Epic, Src::Gog, Src::Other};
    float cx = x;
    for (int i = 0; i < 5; ++i) {
        int cnt = CountGroup(a, i);
        ws label = labels[i];
        ws count = std::to_wstring(cnt);
        float w = 14.0f + 8.0f + r.Measure(label, r.fBody) + 8.0f + r.Measure(count, r.fTiny) + 26.0f;
        D2D1_RECT_F rc = R(cx, y, cx + w, y + CHIPH);
        bool active = (a.filter == i);
        bool hov = InRect(rc, a.mouseX, a.mouseY);
        if (active) {
            r.FillRound(rc, CHIPH * 0.5f, C(theme::accentSoft));
            r.StrokeRound(rc, CHIPH * 0.5f, C(theme::accent, 0.55f), 1.0f);
        } else {
            if (hov) r.FillRound(rc, CHIPH * 0.5f, C(theme::surface2));
            r.StrokeRound(rc, CHIPH * 0.5f, C(theme::border), 1.0f);
        }
        D2D1_RECT_F ir = R(rc.left + 12, rc.top + 10, rc.left + 26, rc.top + 24);
        if (i == 0) {
            r.Icon(G_LIBRARY, r.icSm, ir, C(active ? theme::accent2 : theme::textDim));
        } else {
            StoreIcon(r, chipSrc[i], ir);
        }
        r.Text(label, r.fBody,
               R(rc.left + 30, rc.top, rc.right - 26, rc.bottom),
               C(active ? theme::accent2 : theme::textDim), DWRITE_TEXT_ALIGNMENT_LEADING,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        r.Text(count, r.fTiny, R(rc.right - 26, rc.top, rc.right - 12, rc.bottom),
               C(active ? theme::accent2 : theme::textMute),
               DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        a.hits.chips.push_back({rc, i});
        cx += w + 8.0f;
    }

    float gridTop = y + CHIPH + 24.0f;
    float availW = a.W - SIDEBAR - PAD * 2.0f;
    int cols = (int)((availW + GAP) / (CARDW + GAP));
    if (cols < 1) cols = 1;
    while (cols > 1 && cols * CARDW + (cols - 1) * GAP > availW) --cols;
    a.lastCols = cols;
    a.lastGridTop = gridTop;

    float viewBottom = a.H - STATUS;
    a.lastViewportH = viewBottom - gridTop - 12.0f;

    int n = (int)a.visible.size();
    int rows = (n + cols - 1) / cols;
    float contentH = rows > 0 ? rows * (COVERH + GAP) : 0.0f;
    a.maxScroll = std::max(0.0f, contentH - (viewBottom - gridTop) + 12.0f);
    if (a.scrollTarget > a.maxScroll) a.scrollTarget = a.maxScroll;
    if (a.scroll > a.maxScroll) a.scroll = a.maxScroll;

    if (n == 0) {
        EmptyState(a, R(SIDEBAR, gridTop, a.W, viewBottom));
        return;
    }

    D2D1_RECT_F clip = R(SIDEBAR, gridTop - 2, a.W, viewBottom);
    r.PushRoundClip(clip, 0.0f);
    for (int i = 0; i < n; ++i) {
        int gi = a.visible[(size_t)i];
        int col = i % cols;
        int row = i / cols;
        float px = SIDEBAR + PAD + (float)col * (CARDW + GAP);
        float py = gridTop - a.scroll + (float)row * (COVERH + GAP);
        D2D1_RECT_F card = R(px, py, px + CARDW, py + COVERH);
        if (card.bottom < gridTop - 24 || card.top > viewBottom + 24) continue;
        DrawCard(a, gi, card);
        a.hits.cards.push_back({card, gi});
    }
    r.PopClip();
}

// ---------------------------------------------------------------- settings
static void DrawSettings(App& a) {
    Renderer& r = a.r;
    float x = SIDEBAR + PAD;
    float w = a.W - SIDEBAR - PAD * 2.0f;
    float y = TOPBAR + 20.0f - a.scroll;
    float pad = 24.0f;
    float ix, iw;

    // ---- scan locations
    int roots = (int)a.cfg.roots.size();
    float rowsH = (float)std::max(1, roots) * 38.0f;
    float h1 = 180.0f + rowsH;
    D2D1_RECT_F c1 = R(x, y, x + w, y + h1);
    r.FillRound(c1, 14.0f, C(theme::surface, 0.72f));
    r.StrokeRound(c1, 14.0f, C(theme::border), 1.0f);

    ix = c1.left + pad;
    iw = RW(c1) - pad * 2.0f;
    SectionTitle(r, ix, c1.top + 24.0f, iw, L"Scan locations");
    r.TextW(L"Vortex always checks common launcher folders (Steam, Epic, GOG, EA, Ubisoft, Battle.net and local Games folders) on every fixed drive. Add extra folders below.",
            r.fSmall, R(ix, c1.top + 58, ix + iw, c1.top + 96), C(theme::textDim),
            DWRITE_TEXT_ALIGNMENT_LEADING);

    float ry = c1.top + 104.0f;
    if (roots == 0) {
        r.Text(L"No extra folders yet.", r.fSmall, R(ix, ry, ix + iw, ry + 38), C(theme::textMute),
               DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        ry += 38.0f;
    } else {
        for (int i = 0; i < roots; ++i) {
            D2D1_RECT_F row = R(ix, ry, ix + iw, ry + 38);
            if (i > 0) r.Fill(R(row.left, row.top, row.right, row.top + 1), C(theme::border));
            r.Icon(G_FOLDER, r.ic, R(row.left + 2, row.top + 9, row.left + 22, row.top + 29),
                   C(theme::textDim));
            r.Text(a.cfg.roots[(size_t)i], r.fBody,
                   R(row.left + 30, row.top, row.right - 48, row.bottom), C(theme::text),
                   DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            D2D1_RECT_F del = R(row.right - 32, row.top + 5, row.right - 4, row.top + 33);
            bool dh = InRect(del, a.mouseX, a.mouseY);
            if (dh) r.FillRound(del, 7.0f, C(theme::surface3));
            r.Icon(G_CANCEL, r.ic, del, C(dh ? theme::red : theme::textMute));
            a.hits.rootDel.push_back({del, i});
            ry += 38.0f;
        }
    }

    float by = c1.top + 104.0f + rowsH + 14.0f;
    a.hits.addFolder = R(ix, by, ix + 136, by + 38);
    a.hits.rescan = R(ix + 146, by, ix + 146 + 142, by + 38);
    Btn(r, a.hits.addFolder, G_ADD, L"Add folder", true,
        InRect(a.hits.addFolder, a.mouseX, a.mouseY));
    Btn(r, a.hits.rescan, G_REFRESH, L"Rescan library", false,
        InRect(a.hits.rescan, a.mouseX, a.mouseY));

    // ---- library card
    y = c1.bottom + 22.0f;
    int hiddenN = (int)a.cfg.hidden.size();
    float h2 = 100.0f + 38.0f + 24.0f;
    if (hiddenN > 0) h2 = 100.0f + 38.0f + 22.0f + 24.0f + (float)hiddenN * 34.0f + 16.0f;
    D2D1_RECT_F c2 = R(x, y, x + w, y + h2);
    r.FillRound(c2, 14.0f, C(theme::surface, 0.72f));
    r.StrokeRound(c2, 14.0f, C(theme::border), 1.0f);
    ix = c2.left + pad;
    iw = RW(c2) - pad * 2.0f;
    SectionTitle(r, ix, c2.top + 24.0f, iw, L"Library");
    r.TextW(L"Add a game no launcher knows about, manage hidden titles, or clear cached cover art.",
            r.fSmall, R(ix, c2.top + 58, ix + iw, c2.top + 92), C(theme::textDim),
            DWRITE_TEXT_ALIGNMENT_LEADING);

    by = c2.top + 104.0f;
    a.hits.addGame = R(ix, by, ix + 178, by + 38);
    a.hits.clearCovers = R(ix + 188, by, ix + 188 + 168, by + 38);
    a.hits.openData = R(ix + 366, by, ix + 366 + 156, by + 38);
    Btn(r, a.hits.addGame, G_ADD, L"Add game manually", false,
        InRect(a.hits.addGame, a.mouseX, a.mouseY));
    Btn(r, a.hits.clearCovers, G_REFRESH, L"Clear cover cache", false,
        InRect(a.hits.clearCovers, a.mouseX, a.mouseY));
    Btn(r, a.hits.openData, G_FOLDER, L"Open data folder", false,
        InRect(a.hits.openData, a.mouseX, a.mouseY));

    if (hiddenN > 0) {
        float hy = by + 38.0f + 22.0f;
        r.Text(L"HIDDEN GAMES (" + std::to_wstring(hiddenN) + L")",
               r.fTinyTrack ? r.fTinyTrack : r.fTiny, R(ix, hy, ix + iw, hy + 16),
               C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        float hry = hy + 24.0f;
        for (int i = 0; i < hiddenN; ++i) {
            D2D1_RECT_F row = R(ix, hry, ix + iw, hry + 34);
            if (i > 0) r.Fill(R(row.left, row.top, row.right, row.top + 1), C(theme::border));
            r.Text(a.cfg.hidden[(size_t)i].second, r.fBody,
                   R(row.left, row.top, row.right - 96, row.bottom), C(theme::textDim),
                   DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            D2D1_RECT_F ub = R(row.right - 82, row.top + 4, row.right, row.top + 30);
            bool uh = InRect(ub, a.mouseX, a.mouseY);
            if (uh) r.FillRound(ub, 7.0f, C(theme::surface3));
            r.Text(L"Unhide", r.fSmall, ub, C(uh ? theme::text : theme::accent2),
                   DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            a.hits.unhide.push_back({ub, i});
            hry += 34.0f;
        }
    }

    // ---- supported stores
    y = c2.bottom + 22.0f;
    float h3 = 104.0f + 5.0f * 34.0f + 46.0f;
    D2D1_RECT_F c3 = R(x, y, x + w, y + h3);
    r.FillRound(c3, 14.0f, C(theme::surface, 0.72f));
    r.StrokeRound(c3, 14.0f, C(theme::border), 1.0f);
    ix = c3.left + pad;
    iw = RW(c3) - pad * 2.0f;
    SectionTitle(r, ix, c3.top + 24.0f, iw, L"Stores");
    r.TextW(L"Every store Vortex understands, and how it treats the ones it can't launch.",
            r.fSmall, R(ix, c3.top + 58, ix + iw, c3.top + 92), C(theme::textDim),
            DWRITE_TEXT_ALIGNMENT_LEADING);

    struct StoreRow { Src src; const wchar_t* name; int state; }; // 0 supported, 1 unsupported
    StoreRow srows[10] = {
        {Src::Steam, L"Steam", 0},
        {Src::Epic, L"Epic Games", 0},
        {Src::Gog, L"GOG", 0},
        {Src::EA, L"EA / Origin", 0},
        {Src::Ubisoft, L"Ubisoft Connect", 0},
        {Src::Riot, L"Riot Games", 0},
        {Src::BattleNet, L"Battle.net", 0},
        {Src::Amazon, L"Amazon Games", 0},
        {Src::Other, L"Local folders", 0},
        {Src::Xbox, L"Xbox / Microsoft Store", 1},
    };
    float colW = iw * 0.5f;
    float sy0 = c3.top + 104.0f;
    for (int i = 0; i < 10; ++i) {
        int c = i / 5;
        int rr = i % 5;
        float rx = ix + (float)c * colW;
        float ryy = sy0 + (float)rr * 34.0f;
        D2D1_RECT_F row = R(rx, ryy, rx + colW - 10, ryy + 34);
        if (rr > 0) r.Fill(R(row.left, row.top, row.right, row.top + 1), C(theme::border));
        StoreIcon(r, srows[i].src, R(row.left + 2, row.top + 9, row.left + 20, row.top + 27));
        r.Text(srows[i].name, r.fBody, R(row.left + 28, row.top, row.right - 92, row.bottom),
               C(theme::text), DWRITE_TEXT_ALIGNMENT_LEADING,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        r.Text(srows[i].state == 0 ? L"Supported" : L"Not supported", r.fTiny,
               R(row.right - 92, row.top, row.right - 2, row.bottom),
               C(srows[i].state == 0 ? theme::green : theme::amber),
               DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (srows[i].state != 0) {
            r.Text(L"detected, never added", r.fTiny, R(row.left + 28, row.top + 16,
                                                       row.right - 4, row.top + 32),
                   C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
                   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    }

    float noteY = sy0 + 5.0f * 34.0f + 8.0f;
    r.Text(L"Xbox games are detected and flagged, but Microsoft blocks direct launches - use the Xbox app.",
           r.fTiny, R(ix, noteY, ix + iw, noteY + 20), C(theme::textMute),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    // ---- about card
    y = c3.bottom + 22.0f;
    float h4 = 208.0f;
    D2D1_RECT_F c4 = R(x, y, x + w, y + h4);
    r.FillRound(c4, 14.0f, C(theme::surface, 0.72f));
    r.StrokeRound(c4, 14.0f, C(theme::border), 1.0f);
    ix = c4.left + pad;
    iw = RW(c4) - pad * 2.0f;
    SectionTitle(r, ix, c4.top + 24.0f, iw, L"About");
    r.Text(L"Vortex 1.0.0   \u00B7   native game launcher for Windows", r.fSmall,
           R(ix, c4.top + 62, ix + iw, c4.top + 82), C(theme::textDim),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Text(L"C++17 \u00B7 Win32 \u00B7 Direct2D \u00B7 zero third-party dependencies", r.fSmall,
           R(ix, c4.top + 84, ix + iw, c4.top + 104), C(theme::textDim),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Text(L"MIT licensed - free to use, modify and redistribute. Credit appreciated.", r.fSmall,
           R(ix, c4.top + 106, ix + iw, c4.top + 126), C(theme::textDim),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Text(L"Inspired by Hydra (hydralauncher.gg). Platform names and marks belong to their owners.",
           r.fSmall, R(ix, c4.top + 128, ix + iw, c4.top + 148), C(theme::textDim),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Text(L"Data:  " + DataDir(), r.fTiny, R(ix, c4.top + 158, ix + iw, c4.top + 176),
           C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    float contentBottom = c4.bottom + 24.0f;
    a.maxScroll = std::max(0.0f, contentBottom - (a.H - STATUS));
    if (a.scrollTarget > a.maxScroll) a.scrollTarget = a.maxScroll;
    if (a.scroll > a.maxScroll) a.scroll = a.maxScroll;
}

// ---------------------------------------------------------------- status, menu, toast
static void DrawStatusBar(App& a) {
    Renderer& r = a.r;
    float y = a.H - STATUS;
    r.Fill(R(SIDEBAR, y, a.W, a.H), C(theme::bg, 0.92f));
    r.Fill(R(SIDEBAR, y, a.W, y + 1), C(theme::border));

    ws left;
    if (a.scanning) {
        left = L"Scanning drives - checking launcher libraries and local game folders...";
    } else {
        left = std::to_wstring(a.games.size()) + L" games";
        if (!a.summary.empty()) left += L"   \u00B7   " + a.summary;
    }
    r.Text(left, r.fTiny, R(SIDEBAR + PAD, y, a.W - 380, a.H), C(theme::textMute),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Text(L"Ctrl+F search   \u00B7   Enter launch   \u00B7   F5 rescan", r.fTiny,
           R(a.W - 372, y, a.W - PAD, a.H), C(theme::textMute),
           DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

static void DrawMenu(App& a) {
    if (!a.menuOpen) return;
    if (a.menuGame < 0 || a.menuGame >= (int)a.games.size()) return;
    Renderer& r = a.r;
    const Game& g = a.games[(size_t)a.menuGame];
    float w = a.menuW;
    float h = a.menuH = 248.0f;
    float x = Clampf(a.menuX, 8.0f, a.W - w - 8.0f);
    float y = Clampf(a.menuY, 8.0f, a.H - h - 8.0f);

    r.FillRound(R(x + 2, y + 8, x + w - 2, y + h + 8), 12.0f, C(0x000000, 0.35f));
    r.FillRound(R(x, y, x + w, y + h), 12.0f, C(theme::menuBg));
    r.StrokeRound(R(x, y, x + w, y + h), 12.0f, C(theme::borderStrong), 1.0f);

    r.Text(g.name, r.fSmall, R(x + 16, y + 10, x + w - 16, y + 32), C(theme::textDim),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    r.Fill(R(x + 1, y + 38, x + w - 1, y + 39), C(theme::border));

    float iy = y + 44.0f;
    auto Row = [&](const wchar_t* icon, const ws& label, int id, uint32_t fg) {
        D2D1_RECT_F rr = R(x + 6, iy, x + w - 6, iy + 36);
        bool hv = InRect(rr, a.mouseX, a.mouseY);
        if (hv) r.FillRound(rr, 7.0f, C(theme::surface3));
        r.Icon(icon, r.ic, R(rr.left + 10, rr.top + 8, rr.left + 30, rr.top + 30), C(fg));
        r.Text(label, r.fBody, R(rr.left + 40, rr.top, rr.right - 10, rr.bottom),
               C(hv ? theme::text : 0xFFE8EAF2), DWRITE_TEXT_ALIGNMENT_LEADING,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        a.hits.menu.push_back({rr, id});
        iy += 36.0f;
    };
    auto Sep = [&]() {
        r.Fill(R(x + 12, iy + 4, x + w - 12, iy + 5), C(theme::border));
        iy += 9.0f;
    };

    Row(G_PLAY, L"Launch", 0, theme::accent2);
    Row(G_FOLDER, L"Show in folder", 1, theme::textDim);
    Sep();
    Row(g.favorite ? G_STARF : G_STAR, g.favorite ? L"Remove from favorites" : L"Add to favorites",
        2, g.favorite ? theme::amber : theme::textDim);
    Row(G_REMOVE, L"Hide from library", 3, theme::textDim);
    Sep();
    Row(G_PICTURE, L"Set cover...", 4, theme::textDim);
}

static void DrawToast(App& a) {
    if (a.toastT <= 0.0f || a.toastText.empty()) return;
    Renderer& r = a.r;
    float alpha = Clampf(a.toastT, 0.0f, 1.0f);
    float tw = r.Measure(a.toastText, r.fBody) + 68.0f;
    if (tw > a.W - 80.0f) tw = a.W - 80.0f;
    float h = 44.0f;
    float x = (a.W - tw) * 0.5f;
    float y = a.H - STATUS - 58.0f;
    r.FillRound(R(x, y, x + tw, y + h), 12.0f, C(theme::menuBg, 0.98f * alpha));
    r.StrokeRound(R(x, y, x + tw, y + h), 12.0f, C(theme::borderStrong, alpha), 1.0f);
    r.Circle(x + 22, y + h * 0.5f, 4.0f, C(a.toastErr ? theme::red : theme::green, alpha));
    r.Text(a.toastText, r.fBody, R(x + 34, y, x + tw - 14, y + h), C(theme::text, alpha),
           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

// ---------------------------------------------------------------- Xbox notice
static void DismissXbox(App& a) {
    a.xboxShown = a.xboxGames;
    a.xboxModal = false;
    a.dirty = true;
}

static void DrawXboxModal(App& a) {
    Renderer& r = a.r;
    r.Fill(R(0, 0, a.W, a.H), C(0x000000, 0.62f));

    int total = (int)a.xboxGames.size();
    int shown = std::min(5, total);
    float w = 580.0f;
    float h = 268.0f + (float)shown * 22.0f + (total > shown ? 18.0f : 0.0f);
    float x = (a.W - w) * 0.5f;
    float y = (a.H - h) * 0.5f;
    a.hits.xboxCard = R(x, y, x + w, y + h);

    r.FillRound(R(x + 3, y + 10, x + w - 3, y + h + 10), 18.0f, C(0x000000, 0.45f));
    r.FillRound(a.hits.xboxCard, 18.0f, C(theme::menuBg));
    r.StrokeRound(a.hits.xboxCard, 18.0f, C(theme::borderStrong), 1.0f);

    float pad = 28.0f;
    D2D1_RECT_F tile = R(x + pad, y + pad, x + pad + 46, y + pad + 46);
    r.FillRound(tile, 13.0f, C(0x2E4ED26B));
    StoreIcon(r, Src::Xbox, R(tile.left + 10, tile.top + 10, tile.right - 10, tile.bottom - 10));

    r.Text(L"Xbox game install detected", r.fH2, R(tile.right + 16, y + pad + 2, x + w - pad,
                                                   y + pad + 28),
           C(theme::text), DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    ws sub = (total == 1) ? L"1 Xbox / Microsoft Store title found on this PC"
                          : std::to_wstring(total) + L" Xbox / Microsoft Store titles found on this PC";
    r.Text(sub, r.fSmall, R(tile.right + 16, y + pad + 28, x + w - pad, y + pad + 48),
           C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    ws body = L"Vortex doesn't support Xbox games. Microsoft blocks direct launching of UWP "
              L"titles - they can only be started through the Xbox app, so a library entry "
              L"would just fail.";
    r.TextW(body, r.fSmall, R(x + pad, y + pad + 62, x + w - pad, y + pad + 130),
            C(theme::textDim), DWRITE_TEXT_ALIGNMENT_LEADING);

    float ly = y + pad + 138.0f;
    r.Text(L"DETECTED", r.fTinyTrack ? r.fTinyTrack : r.fTiny, R(x + pad, ly, x + w - pad, ly + 16),
           C(theme::textMute), DWRITE_TEXT_ALIGNMENT_LEADING,
           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    ly += 20.0f;
    for (int i = 0; i < shown; ++i) {
        r.Circle(x + pad + 4, ly + 10, 2.5f, C(SrcColor(Src::Xbox), 0.85f));
        r.Text(a.xboxGames[(size_t)i], r.fBody, R(x + pad + 14, ly, x + w - pad, ly + 20),
               C(theme::text), DWRITE_TEXT_ALIGNMENT_LEADING,
               DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        ly += 22.0f;
    }
    if (total > shown) {
        r.Text(L"+ " + std::to_wstring(total - shown) + L" more", r.fTiny,
               R(x + pad + 14, ly, x + w - pad, ly + 18), C(theme::textMute),
               DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    float by = y + h - pad - 38.0f;
    a.hits.xboxOk = R(x + w - pad - 132, by, x + w - pad, by + 38.0f);
    Btn(r, a.hits.xboxOk, nullptr, L"Got it", true,
        InRect(a.hits.xboxOk, a.mouseX, a.mouseY));
}

// ---------------------------------------------------------------- draw entry
void UIDraw(App& a) {
    a.hits = HitRects{};
    UIBuildVisible(a);

    if (a.W < 600.0f || a.H < 400.0f) {
        a.r.Fill(R(0, 0, a.W, a.H), C(theme::bg));
        return;
    }

    a.r.Fill(R(0, 0, a.W, a.H), C(theme::bg));
    a.r.VGrad(R(0, 0, a.W, a.H), 0xFF11131A, theme::bg);

    DrawSidebar(a);
    DrawTopbar(a);
    if (a.view == View::Settings) DrawSettings(a);
    else DrawLibrary(a);
    DrawStatusBar(a);
    if (a.menuOpen) DrawMenu(a);
    DrawToast(a);
    if (a.xboxModal) DrawXboxModal(a);

    // our own 1px edge, so focus changes never alter the outline
    float radius = IsZoomed(a.hwnd) ? 0.0f : 8.0f;
    a.r.StrokeRound(R(0.5f, 0.5f, a.W - 0.5f, a.H - 0.5f), radius, C(theme::border, 0.8f), 1.0f);
}

// ---------------------------------------------------------------- input
void UIMouseMove(App& a, float x, float y) {
    a.mouseX = x;
    a.mouseY = y;

    int hc = -1;
    for (auto& c : a.hits.cards)
        if (InRect(c.first, x, y)) { hc = c.second; break; }
    if (hc != a.hoverCard) {
        a.hoverCard = hc;
        a.hoverT = 0.0f;
        a.dirty = true;
    }

    bool hand = false;
    auto any = [&](const D2D1_RECT_F& rc) {
        if (InRect(rc, x, y)) hand = true;
    };
    any(a.hits.search);
    any(a.hits.searchClear);
    any(a.hits.scan);
    any(a.hits.bMin);
    any(a.hits.bMax);
    any(a.hits.bClose);
    any(a.hits.navLib);
    any(a.hits.navFav);
    any(a.hits.navSet);
    any(a.hits.addFolder);
    any(a.hits.rescan);
    any(a.hits.addGame);
    any(a.hits.clearCovers);
    any(a.hits.openData);
    any(a.hits.emptyAdd);
    any(a.hits.emptyScan);
    any(a.hits.xboxOk);
    for (auto& c : a.hits.chips) any(c.first);
    for (auto& s : a.hits.sources) any(s.first);
    for (auto& c : a.hits.cards) any(c.first);
    for (auto& m : a.hits.menu) any(m.first);
    for (auto& rd : a.hits.rootDel) any(rd.first);
    for (auto& u : a.hits.unhide) any(u.first);
    a.cursorHand = hand;
}

void UIMouseDown(App& a, float x, float y, bool right) {
    a.mouseX = x;
    a.mouseY = y;

    if (a.xboxModal) {
        if (!right && InRect(a.hits.xboxOk, x, y)) DismissXbox(a);
        return;
    }

    if (right) {
        for (auto& c : a.hits.cards) {
            if (InRect(c.first, x, y)) {
                a.selected = c.second;
                a.menuGame = c.second;
                a.menuX = x;
                a.menuY = y;
                a.menuOpen = true;
                a.dirty = true;
                return;
            }
        }
        a.menuOpen = false;
        a.dirty = true;
        return;
    }

    if (a.menuOpen) {
        for (auto& m : a.hits.menu) {
            if (InRect(m.first, x, y)) {
                int gid = a.menuGame;
                int id = m.second;
                a.menuOpen = false;
                a.dirty = true;
                if (id == 0) a.Launch(gid);
                else if (id == 1) a.ShowInFolder(gid);
                else if (id == 2) a.ToggleFavorite(gid);
                else if (id == 3) a.HideGame(gid);
                else if (id == 4) SetCoverDialog(a, gid);
                return;
            }
        }
        a.menuOpen = false;
        a.dirty = true;
        return;
    }

    if (InRect(a.hits.bMin, x, y)) { ShowWindow(a.hwnd, SW_MINIMIZE); return; }
    if (InRect(a.hits.bMax, x, y)) {
        ShowWindow(a.hwnd, IsZoomed(a.hwnd) ? SW_RESTORE : SW_MAXIMIZE);
        return;
    }
    if (InRect(a.hits.bClose, x, y)) { PostMessageW(a.hwnd, WM_CLOSE, 0, 0); return; }

    if (InRect(a.hits.navLib, x, y)) { a.SetView(0); return; }
    if (InRect(a.hits.navFav, x, y)) { a.SetView(1); return; }
    if (InRect(a.hits.navSet, x, y)) { a.SetView(2); return; }

    if (InRect(a.hits.searchClear, x, y)) {
        a.query.clear();
        a.caret = 0;
        a.searchFocus = true;
        a.dirty = true;
        return;
    }
    if (InRect(a.hits.search, x, y)) {
        a.searchFocus = true;
        a.caret = a.query.size();
        a.caretClock = GetTickCount64();
        a.caretOn = true;
        a.dirty = true;
        return;
    }
    if (a.searchFocus) {
        a.searchFocus = false;
        a.dirty = true;
    }

    if (InRect(a.hits.scan, x, y)) {
        if (!a.scanning) a.StartScan();
        return;
    }

    for (auto& c : a.hits.chips) {
        if (InRect(c.first, x, y)) {
            a.filter = c.second;
            a.scroll = 0.0f;
            a.scrollTarget = 0.0f;
            a.dirty = true;
            return;
        }
    }
    for (auto& s : a.hits.sources) {
        if (InRect(s.first, x, y)) {
            a.filter = s.second;
            if (a.view == View::Settings) a.SetView(0);
            a.scroll = 0.0f;
            a.scrollTarget = 0.0f;
            a.dirty = true;
            return;
        }
    }

    if (InRect(a.hits.addFolder, x, y) || InRect(a.hits.emptyAdd, x, y)) {
        ws p;
        if (PickFolder(a.hwnd, p)) {
            a.cfg.roots.push_back(p);
            a.SaveAll();
            a.StartScan();
        }
        return;
    }
    if (InRect(a.hits.rescan, x, y) || InRect(a.hits.emptyScan, x, y)) {
        a.StartScan();
        return;
    }
    if (InRect(a.hits.addGame, x, y)) { AddGameDialog(a); return; }
    if (InRect(a.hits.clearCovers, x, y)) {
        CoversClear();
        a.r.ClearCoverCache();
        a.ToastMsg(L"Cover cache cleared");
        return;
    }
    if (InRect(a.hits.openData, x, y)) {
        ShellExecuteW(a.hwnd, L"open", DataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
    for (auto& rd : a.hits.rootDel) {
        if (InRect(rd.first, x, y)) {
            int i = rd.second;
            if (i >= 0 && i < (int)a.cfg.roots.size()) {
                a.cfg.roots.erase(a.cfg.roots.begin() + i);
                a.SaveAll();
                a.StartScan();
            }
            return;
        }
    }
    for (auto& u : a.hits.unhide) {
        if (InRect(u.first, x, y)) {
            a.Unhide((size_t)u.second);
            return;
        }
    }

    for (auto& c : a.hits.cards) {
        if (InRect(c.first, x, y)) {
            a.selected = c.second;
            a.dirty = true;
            return;
        }
    }
}

void UIWheel(App& a, float x, float y, int delta) {
    if (a.xboxModal) return;
    if (x < SIDEBAR || y < TOPBAR || a.menuOpen) return;
    a.scrollTarget -= ((float)delta / (float)WHEEL_DELTA) * 96.0f;
    a.scrollTarget = Clampf(a.scrollTarget, 0.0f, std::max(0.0f, a.maxScroll));
    a.dirty = true;
}

bool UIKey(App& a, int vk, bool ctrl, bool shift) {
    (void)shift;
    if (a.xboxModal) {
        if (vk == VK_ESCAPE || vk == VK_RETURN || vk == VK_SPACE) {
            DismissXbox(a);
            return true;
        }
        return true; // modal swallows the rest
    }
    if (vk == VK_ESCAPE) {
        if (a.menuOpen) { a.menuOpen = false; a.dirty = true; return true; }
        if (a.searchFocus) { a.searchFocus = false; a.dirty = true; return true; }
        return false;
    }
    if (ctrl && vk == 'F') {
        a.searchFocus = true;
        a.caret = a.query.size();
        a.caretClock = GetTickCount64();
        a.caretOn = true;
        a.dirty = true;
        return true;
    }
    if (vk == VK_F5) { a.StartScan(); return true; }
    if (vk == VK_RETURN) {
        if (a.selected >= 0) { a.Launch(a.selected); return true; }
        return false;
    }
    if (a.searchFocus && vk == VK_BACK) {
        size_t c = std::min(a.caret, a.query.size());
        if (c > 0) {
            a.query.erase(a.query.begin() + (ptrdiff_t)(c - 1));
            a.caret = c - 1;
            a.dirty = true;
        }
        return true;
    }
    if (a.searchFocus && vk == VK_LEFT) {
        if (a.caret > 0) --a.caret;
        a.dirty = true;
        return true;
    }
    if (a.searchFocus && vk == VK_RIGHT) {
        if (a.caret < a.query.size()) ++a.caret;
        a.dirty = true;
        return true;
    }
    if (vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT) {
        if (a.visible.empty()) return true;
        int pos = 0;
        for (int i = 0; i < (int)a.visible.size(); ++i)
            if (a.visible[(size_t)i] == a.selected) { pos = i; break; }
        int cols = std::max(1, a.lastCols);
        if (vk == VK_LEFT) pos -= 1;
        else if (vk == VK_RIGHT) pos += 1;
        else if (vk == VK_UP) pos -= cols;
        else pos += cols;
        pos = Clampi(pos, 0, (int)a.visible.size() - 1);
        a.selected = a.visible[(size_t)pos];
        UIScrollToCard(a, a.selected);
        a.dirty = true;
        return true;
    }
    return false;
}

bool UIChar(App& a, wchar_t ch) {
    if (a.xboxModal) return false;
    if (!a.searchFocus) return false;
    if (ch < 32 || ch == 127) return false;
    size_t c = std::min(a.caret, a.query.size());
    a.query.insert(a.query.begin() + (ptrdiff_t)c, ch);
    a.caret = c + 1;
    a.scroll = 0.0f;
    a.scrollTarget = 0.0f;
    a.caretClock = GetTickCount64();
    a.caretOn = true;
    a.dirty = true;
    return true;
}

bool UITick(App& a, float dt) {
    bool inv = a.dirty;
    a.dirty = false;

    if (a.searchFocus) {
        ULONGLONG now = GetTickCount64();
        if (now - a.caretClock >= 530) {
            a.caretOn = !a.caretOn;
            a.caretClock = now;
            inv = true;
        }
    }

    if (fabsf(a.scrollTarget - a.scroll) > 0.3f) {
        a.scroll += (a.scrollTarget - a.scroll) * std::min(1.0f, dt * 18.0f);
        inv = true;
    } else if (a.scroll != a.scrollTarget) {
        a.scroll = a.scrollTarget;
        inv = true;
    }

    float target = (a.hoverCard >= 0) ? 1.0f : 0.0f;
    if (fabsf(target - a.hoverT) > 0.01f) {
        a.hoverT += (target - a.hoverT) * std::min(1.0f, dt * 16.0f);
        inv = true;
    } else {
        a.hoverT = target;
    }

    if (a.toastT > 0.0f) {
        a.toastT -= dt;
        if (a.toastT < 0.0f) a.toastT = 0.0f;
        inv = true;
    }
    if (a.scanning) {
        a.spin += dt * 5.0f;
        inv = true;
    }
    if (CoversPending() > 0) inv = true;
    return inv;
}

bool UIInCaption(App& a, float x, float y) {
    if (y >= TOPBAR) return false;
    if (x < SIDEBAR) return true;
    if (InRect(a.hits.search, x, y) || InRect(a.hits.scan, x, y)) return false;
    if (InRect(a.hits.bMin, x, y) || InRect(a.hits.bMax, x, y) || InRect(a.hits.bClose, x, y))
        return false;
    return true;
}

void UIScrollToCard(App& a, int gameIdx) {
    int pos = -1;
    for (int i = 0; i < (int)a.visible.size(); ++i)
        if (a.visible[(size_t)i] == gameIdx) { pos = i; break; }
    if (pos < 0) return;
    int cols = std::max(1, a.lastCols);
    int row = pos / cols;
    float top = (float)row * (COVERH + GAP);
    float bottom = top + COVERH;
    float viewH = a.lastViewportH;
    if (viewH <= 0.0f) return;
    if (top < a.scroll) a.scrollTarget = top - 8.0f;
    else if (bottom > a.scroll + viewH) a.scrollTarget = bottom - viewH + 8.0f;
    a.scrollTarget = Clampf(a.scrollTarget, 0.0f, std::max(0.0f, a.maxScroll));
    a.dirty = true;
}
