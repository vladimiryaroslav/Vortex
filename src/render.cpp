#include "render.h"
#include "config.h"
#include <dxgiformat.h>
#include <objbase.h>
#include <cstring>

static IDWriteTextFormat* MakeFmt(IDWriteFactory* dw, const wchar_t* family,
                                  DWRITE_FONT_WEIGHT weight, float size) {
    IDWriteTextFormat* f = nullptr;
    HRESULT hr = dw->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
    if (FAILED(hr) || !f) return nullptr;
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    return f;
}

static ID2D1Bitmap* LoadImageFile(IWICImagingFactory* wic, ID2D1RenderTarget* rt, const ws& path) {
    IWICBitmapDecoder* dec = nullptr;
    if (FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                              WICDecodeMetadataCacheOnLoad, &dec)) || !dec)
        return nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    ID2D1Bitmap* out = nullptr;
    if (SUCCEEDED(dec->GetFrame(0, &frame)) && frame) {
        IWICFormatConverter* conv = nullptr;
        if (SUCCEEDED(wic->CreateFormatConverter(&conv)) && conv) {
            if (SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA,
                                           WICBitmapDitherTypeNone, nullptr, 0.0,
                                           WICBitmapPaletteTypeCustom)) &&
                SUCCEEDED(rt->CreateBitmapFromWicBitmap(conv, nullptr, &out))) {
                // ok
            }
            conv->Release();
        }
        frame->Release();
    }
    dec->Release();
    return out;
}

bool Renderer::Init() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory)) || !factory)
        return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&dw))) || !dw)
        return false;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&wic))) || !wic)
        return false;

    const wchar_t* ui = L"Segoe UI";
    fTiny = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_NORMAL, 10.5f);
    fSmall = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_NORMAL, 12.0f);
    fBody = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_NORMAL, 13.0f);
    fLabel = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_SEMI_BOLD, 13.5f);
    fH3 = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_SEMI_BOLD, 15.5f);
    fH2 = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_SEMI_BOLD, 17.5f);
    fTitle = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_SEMI_BOLD, 21.0f);
    fLogo = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_BOLD, 18.0f);
    fHero = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_BOLD, 40.0f);

    const wchar_t* icons = L"Segoe MDL2 Assets";
    icSm = MakeFmt(dw, icons, DWRITE_FONT_WEIGHT_NORMAL, 11.0f);
    ic = MakeFmt(dw, icons, DWRITE_FONT_WEIGHT_NORMAL, 15.0f);
    icLg = MakeFmt(dw, icons, DWRITE_FONT_WEIGHT_NORMAL, 22.0f);
    icXl = MakeFmt(dw, icons, DWRITE_FONT_WEIGHT_NORMAL, 40.0f);
    if (!icSm) icSm = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_NORMAL, 11.0f);
    if (!ic) ic = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_NORMAL, 15.0f);
    if (!icLg) icLg = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_NORMAL, 22.0f);
    if (!icXl) icXl = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_NORMAL, 40.0f);

    // tracked tiny label format
    fTinyTrack = MakeFmt(dw, ui, DWRITE_FONT_WEIGHT_SEMI_BOLD, 9.5f);

    if (!fTiny || !fSmall || !fBody || !fLabel || !fH3 || !fH2 || !fTitle || !fLogo || !fHero ||
        !icSm || !ic || !icLg || !icXl)
        return false;

    if (FAILED(dw->CreateEllipsisTrimmingSign(fBody, &ellipsis))) return false;
    return true;
}

bool Renderer::Ensure(HWND hwnd, int pxW, int pxH) {
    if (pxW <= 0 || pxH <= 0) return false;
    float want = (float)GetDpiForWindow(hwnd);
    if (want <= 0) want = 96.0f;
    if (rt && fabsf(want - dpi) > 0.5f) DropTarget();

    if (rt) {
        D2D1_SIZE_U sz = rt->GetPixelSize();
        if ((int)sz.width != pxW || (int)sz.height != pxH)
            rt->Resize(D2D1::SizeU((UINT32)pxW, (UINT32)pxH));
        return true;
    }

    dpi = want;
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi, dpi);
    HRESULT hr = factory->CreateHwndRenderTarget(
        props, D2D1::HwndRenderTargetProperties(hwnd, D2D1::SizeU((UINT32)pxW, (UINT32)pxH)),
        &rt);
    if (FAILED(hr) || !rt) {
        rt = nullptr;
        return false;
    }
    rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    rt->CreateSolidColorBrush(C(0xFFFFFFFF), &brush);
    ClearCoverCache();
    return true;
}

void Renderer::DropTarget() {
    for (auto& kv : bmps)
        if (kv.second) kv.second->Release();
    bmps.clear();
    bmpFail.clear();
    for (auto& kv : resIcons)
        if (kv.second) kv.second->Release();
    resIcons.clear();
    resFail.clear();
    for (auto& kv : shellIcons)
        if (kv.second) kv.second->Release();
    shellIcons.clear();
    shellFail.clear();
    for (auto& kv : platformIcons)
        if (kv.second) kv.second->Release();
    platformIcons.clear();
    platformTried.clear();
    for (auto& c : clipStack) {
        if (c.geom) c.geom->Release();
        if (c.layer) c.layer->Release();
    }
    clipStack.clear();
    if (brush) { brush->Release(); brush = nullptr; }
    if (rt) { rt->Release(); rt = nullptr; }
}

void Renderer::ClearCoverCache() {
    for (auto& kv : bmps)
        if (kv.second) kv.second->Release();
    bmps.clear();
    bmpFail.clear();
}

void Renderer::Begin(const D2D1_COLOR_F& clearColor) {
    if (!rt) return;
    rt->BeginDraw();
    rt->Clear(clearColor);
}

bool Renderer::End() {
    if (!rt) return false;
    HRESULT hr = rt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        DropTarget();
        return false;
    }
    return SUCCEEDED(hr);
}

void Renderer::Brush(const D2D1_COLOR_F& c) {
    if (!brush) return;
    brush->SetColor(c);
}

void Renderer::Fill(D2D1_RECT_F rc, const D2D1_COLOR_F& c) {
    if (!rt || !brush) return;
    Brush(c);
    rt->FillRectangle(rc, brush);
}

void Renderer::FillRound(D2D1_RECT_F rc, float radius, const D2D1_COLOR_F& c) {
    if (!rt || !brush) return;
    Brush(c);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), brush);
}

void Renderer::StrokeRound(D2D1_RECT_F rc, float radius, const D2D1_COLOR_F& c, float width) {
    if (!rt || !brush) return;
    Brush(c);
    // keep strokes crisp: inset by half the width so the border stays inside the rect
    D2D1_RECT_F in = rc;
    in.left += width * 0.5f; in.top += width * 0.5f;
    in.right -= width * 0.5f; in.bottom -= width * 0.5f;
    rt->DrawRoundedRectangle(D2D1::RoundedRect(in, radius, radius), brush, width);
}

void Renderer::Circle(float cx, float cy, float radius, const D2D1_COLOR_F& c) {
    if (!rt || !brush) return;
    Brush(c);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), brush);
}

void Renderer::StrokeCircle(float cx, float cy, float radius, const D2D1_COLOR_F& c, float width) {
    if (!rt || !brush) return;
    Brush(c);
    rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), brush, width);
}

void Renderer::Line(float x1, float y1, float x2, float y2, const D2D1_COLOR_F& c, float width) {
    if (!rt || !brush) return;
    Brush(c);
    rt->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), brush, width);
}

void Renderer::HGrad(D2D1_RECT_F rc, uint32_t left, uint32_t right) {
    if (!rt) return;
    D2D1_GRADIENT_STOP stops[2];
    stops[0].position = 0.0f;
    stops[0].color = C(left);
    stops[1].position = 1.0f;
    stops[1].color = C(right);
    ID2D1GradientStopCollection* gc = nullptr;
    if (FAILED(rt->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2,
                                                D2D1_EXTEND_MODE_CLAMP, &gc)) || !gc)
        return;
    ID2D1LinearGradientBrush* gb = nullptr;
    if (SUCCEEDED(rt->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(rc.left, rc.top),
                                                D2D1::Point2F(rc.right, rc.top)),
            gc, &gb)) && gb) {
        rt->FillRectangle(rc, gb);
        gb->Release();
    }
    gc->Release();
}

void Renderer::VGrad(D2D1_RECT_F rc, uint32_t top, uint32_t bottom) {
    if (!rt) return;
    D2D1_GRADIENT_STOP stops[2];
    stops[0].position = 0.0f;
    stops[0].color = C(top);
    stops[1].position = 1.0f;
    stops[1].color = C(bottom);
    ID2D1GradientStopCollection* gc = nullptr;
    if (FAILED(rt->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2,
                                                D2D1_EXTEND_MODE_CLAMP, &gc)) || !gc)
        return;
    ID2D1LinearGradientBrush* gb = nullptr;
    if (SUCCEEDED(rt->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(rc.left, rc.top),
                                                D2D1::Point2F(rc.left, rc.bottom)),
            gc, &gb)) && gb) {
        rt->FillRectangle(rc, gb);
        gb->Release();
    }
    gc->Release();
}

void Renderer::Text(const ws& s, IDWriteTextFormat* fmt, D2D1_RECT_F rc, const D2D1_COLOR_F& c,
                    DWRITE_TEXT_ALIGNMENT ta, DWRITE_PARAGRAPH_ALIGNMENT pa) {
    if (!rt || !dw || !fmt || s.empty()) return;
    float w = RW(rc), h = RH(rc);
    if (w <= 0.5f || h <= 0.5f) return;
    IDWriteTextLayout* lay = nullptr;
    if (FAILED(dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), fmt, w, h, &lay)) || !lay)
        return;
    lay->SetTextAlignment(ta);
    lay->SetParagraphAlignment(pa);
    lay->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    lay->SetTrimming(&trim, ellipsis);
    Brush(c);
    rt->DrawTextLayout(D2D1::Point2F(rc.left, rc.top), lay, brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    lay->Release();
}

void Renderer::TextW(const ws& s, IDWriteTextFormat* fmt, D2D1_RECT_F rc, const D2D1_COLOR_F& c,
                     DWRITE_TEXT_ALIGNMENT ta) {
    if (!rt || !dw || !fmt || s.empty()) return;
    float w = RW(rc), h = RH(rc);
    if (w <= 0.5f || h <= 0.5f) return;
    IDWriteTextLayout* lay = nullptr;
    if (FAILED(dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), fmt, w, h, &lay)) || !lay)
        return;
    lay->SetTextAlignment(ta);
    lay->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    lay->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    Brush(c);
    rt->DrawTextLayout(D2D1::Point2F(rc.left, rc.top), lay, brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    lay->Release();
}

void Renderer::Icon(const ws& glyph, IDWriteTextFormat* fmt, D2D1_RECT_F rc, const D2D1_COLOR_F& c) {
    Text(glyph, fmt, rc, c, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

float Renderer::Measure(const ws& s, IDWriteTextFormat* fmt) {
    if (!dw || !fmt || s.empty()) return 0.0f;
    IDWriteTextLayout* lay = nullptr;
    if (FAILED(dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), fmt, 100000.0f, 2000.0f, &lay)) ||
        !lay)
        return 0.0f;
    DWRITE_TEXT_METRICS m{};
    lay->GetMetrics(&m);
    lay->Release();
    return m.widthIncludingTrailingWhitespace;
}

ID2D1Bitmap* Renderer::Cover(const ws& id) {
    if (!rt || !wic) return nullptr;
    auto it = bmps.find(id);
    if (it != bmps.end()) return it->second;
    auto f = bmpFail.find(id);
    if (f != bmpFail.end() && f->second >= 3) return nullptr;

    ws base = CoversDir() + L"\\" + id;
    const wchar_t* exts[] = {L".jpg", L".png", L".jpeg"};
    for (const wchar_t* e : exts) {
        ws p = base + e;
        std::error_code ec;
        if (!fs::exists(p, ec) || ec) continue;
        ID2D1Bitmap* b = LoadImageFile(wic, rt, p);
        if (b) {
            bmps[id] = b;
            return b;
        }
        bmpFail[id] = (f != bmpFail.end() ? f->second : 0) + 1;
        return nullptr;
    }
    return nullptr;
}

void Renderer::ForgetCover(const ws& id) {
    auto it = bmps.find(id);
    if (it != bmps.end()) {
        if (it->second) it->second->Release();
        bmps.erase(it);
    }
    bmpFail.erase(id);
}

void Renderer::DrawCoverImg(ID2D1Bitmap* bmp, D2D1_RECT_F rc, float radius) {
    if (!rt || !bmp) return;
    D2D1_SIZE_F sz = bmp->GetSize();
    if (sz.width <= 0 || sz.height <= 0) return;
    float dw = RW(rc), dh = RH(rc);
    if (dw <= 0 || dh <= 0) return;
    float sAsp = sz.width / sz.height;
    float dAsp = dw / dh;
    D2D1_RECT_F src;
    if (sAsp > dAsp) {
        float w = sz.height * dAsp;
        float x = (sz.width - w) * 0.5f;
        src = R(x, 0, x + w, sz.height);
    } else {
        float h = sz.width / dAsp;
        float y = (sz.height - h) * 0.5f;
        src = R(0, y, sz.width, y + h);
    }
    PushRoundClip(rc, radius);
    rt->DrawBitmap(bmp, rc, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, src);
    PopClip();
}

void Renderer::DrawBitmapFit(ID2D1Bitmap* bmp, D2D1_RECT_F rc) {
    if (!rt || !bmp) return;
    D2D1_SIZE_F sz = bmp->GetSize();
    if (sz.width <= 0 || sz.height <= 0) return;
    float dw = RW(rc), dh = RH(rc);
    if (dw <= 0 || dh <= 0) return;
    float k = (dw / sz.width < dh / sz.height) ? dw / sz.width : dh / sz.height;
    float w = sz.width * k;
    float h = sz.height * k;
    float x = rc.left + (dw - w) * 0.5f;
    float y = rc.top + (dh - h) * 0.5f;
    rt->DrawBitmap(bmp, R(x, y, x + w, y + h), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
}

ID2D1Bitmap* Renderer::ResourceIcon(const ws& name) {
    if (!rt || !wic) return nullptr;
    auto it = resIcons.find(name);
    if (it != resIcons.end()) return it->second;
    if (resFail.count(name)) return nullptr;

    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, name.c_str(), RT_RCDATA);
    if (!res) { resFail[name] = true; return nullptr; }
    DWORD sz = SizeofResource(mod, res);
    HGLOBAL hg = LoadResource(mod, res);
    void* data = hg ? LockResource(hg) : nullptr;
    if (!data || sz == 0) { resFail[name] = true; return nullptr; }

    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, sz);
    if (!mem) { resFail[name] = true; return nullptr; }
    void* dst = GlobalLock(mem);
    memcpy(dst, data, sz);
    GlobalUnlock(mem);

    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(mem, TRUE, &stream)) || !stream) {
        GlobalFree(mem);
        resFail[name] = true;
        return nullptr;
    }

    ID2D1Bitmap* out = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    if (SUCCEEDED(wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad,
                                               &dec)) && dec) {
        IWICBitmapFrameDecode* frame = nullptr;
        if (SUCCEEDED(dec->GetFrame(0, &frame)) && frame) {
            IWICFormatConverter* conv = nullptr;
            if (SUCCEEDED(wic->CreateFormatConverter(&conv)) && conv) {
                if (SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA,
                                               WICBitmapDitherTypeNone, nullptr, 0.0,
                                               WICBitmapPaletteTypeCustom)))
                    rt->CreateBitmapFromWicBitmap(conv, nullptr, &out);
                conv->Release();
            }
            frame->Release();
        }
        dec->Release();
    }
    stream->Release();

    if (out) resIcons[name] = out;
    else resFail[name] = true;
    return out;
}

ID2D1Bitmap* Renderer::ShellIcon(const ws& path) {
    if (!rt || !wic) return nullptr;
    ws key = Lower(path);
    auto it = shellIcons.find(key);
    if (it != shellIcons.end()) return it->second;
    if (shellFail.count(key)) return nullptr;

    SHFILEINFOW sfi{};
    if (!SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) ||
        !sfi.hIcon) {
        shellFail[key] = true;
        return nullptr;
    }

    ID2D1Bitmap* out = nullptr;
    IWICBitmap* wb = nullptr;
    if (SUCCEEDED(wic->CreateBitmapFromHICON(sfi.hIcon, &wb)) && wb) {
        rt->CreateBitmapFromWicBitmap(wb, nullptr, &out);
        wb->Release();
    }
    DestroyIcon(sfi.hIcon);

    if (out) shellIcons[key] = out;
    else shellFail[key] = true;
    return out;
}

ID2D1Bitmap* Renderer::ExplorerIcon() {
    if (!rt || !wic) return nullptr;
    if (ID2D1Bitmap* bundled = ResourceIcon(L"explorer_icon")) return bundled;

    ws key = L"::explorer_folder";
    auto it = shellIcons.find(key);
    if (it != shellIcons.end()) return it->second;
    if (shellFail.count(key)) return nullptr;

    HICON icon = nullptr;
    SHSTOCKICONINFO sii{};
    sii.cbSize = sizeof(sii);
    if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_LARGEICON, &sii)) &&
        sii.hIcon)
        icon = sii.hIcon;
    if (!icon) {
        wchar_t win[MAX_PATH]{};
        GetWindowsDirectoryW(win, MAX_PATH);
        SHFILEINFOW sfi{};
        if (SHGetFileInfoW((ws(win) + L"\\explorer.exe").c_str(), 0, &sfi, sizeof(sfi),
                           SHGFI_ICON | SHGFI_LARGEICON))
            icon = sfi.hIcon;
    }
    if (!icon) {
        shellFail[key] = true;
        return nullptr;
    }

    ID2D1Bitmap* out = nullptr;
    IWICBitmap* wb = nullptr;
    if (SUCCEEDED(wic->CreateBitmapFromHICON(icon, &wb)) && wb) {
        rt->CreateBitmapFromWicBitmap(wb, nullptr, &out);
        wb->Release();
    }
    DestroyIcon(icon);
    if (out) shellIcons[key] = out;
    else shellFail[key] = true;
    return out;
}

ID2D1Bitmap* Renderer::PlatformIcon(Src src) {
    int k = (int)src;
    auto it = platformIcons.find(k);
    if (it != platformIcons.end()) return it->second;
    if (platformTried.count(k)) return nullptr;
    platformTried[k] = true;

    wchar_t buf[MAX_PATH]{};
    ws pf, pf86;
    if (GetEnvironmentVariableW(L"ProgramFiles", buf, MAX_PATH)) pf = buf;
    if (GetEnvironmentVariableW(L"ProgramFiles(x86)", buf, MAX_PATH)) pf86 = buf;

    std::vector<ws> cands;
    switch (src) {
        case Src::Steam:
            cands = {pf86 + L"\\Steam\\steam.exe", pf + L"\\Steam\\steam.exe"};
            break;
        case Src::Epic:
            cands = {pf86 + L"\\Epic Games\\Launcher\\Portal\\Binaries\\Win64\\EpicGamesLauncher.exe",
                     pf + L"\\Epic Games\\Launcher\\Portal\\Binaries\\Win64\\EpicGamesLauncher.exe"};
            break;
        case Src::Gog:
            cands = {pf86 + L"\\GOG Galaxy\\GalaxyClient.exe",
                     pf + L"\\GOG Galaxy\\GalaxyClient.exe"};
            break;
        case Src::EA:
            cands = {pf + L"\\Electronic Arts\\EA Desktop\\EA Desktop\\EADesktop.exe",
                     pf86 + L"\\Electronic Arts\\EA Desktop\\EA Desktop\\EADesktop.exe"};
            break;
        case Src::Ubisoft:
            cands = {pf86 + L"\\Ubisoft\\Ubisoft Game Launcher\\UbisoftConnect.exe",
                     pf + L"\\Ubisoft\\Ubisoft Game Launcher\\UbisoftConnect.exe"};
            break;
        case Src::Riot:
            cands = {L"C:\\Riot Games\\Riot Client\\RiotClientServices.exe"};
            break;
        case Src::BattleNet:
            cands = {pf86 + L"\\Battle.net\\Battle.net Launcher.exe",
                     pf + L"\\Battle.net\\Battle.net Launcher.exe"};
            break;
        default:
            break;
    }

    for (auto& p : cands) {
        std::error_code ec;
        if (!fs::exists(p, ec)) continue;
        if (ID2D1Bitmap* b = ShellIcon(p)) {
            platformIcons[k] = b;
            return b;
        }
    }
    platformIcons[k] = nullptr;
    return nullptr;
}

void Renderer::PushRoundClip(D2D1_RECT_F rc, float radius) {
    if (!rt || !factory) return;
    ID2D1RoundedRectangleGeometry* geom = nullptr;
    if (FAILED(factory->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(rc, radius, radius), &geom)) || !geom)
        return;
    ID2D1Layer* lay = nullptr;
    if (FAILED(rt->CreateLayer(nullptr, &lay)) || !lay) {
        geom->Release();
        return;
    }

    D2D1_LAYER_PARAMETERS p{};
    p.contentBounds = D2D1::InfiniteRect();
    p.geometricMask = geom;
    p.maskAntialiasMode = D2D1_ANTIALIAS_MODE_PER_PRIMITIVE;
    p.maskTransform = D2D1::Matrix3x2F::Identity();
    p.opacity = 1.0f;
    p.opacityBrush = nullptr;
    p.layerOptions = D2D1_LAYER_OPTIONS_NONE;
    rt->PushLayer(p, lay);
    clipStack.push_back({geom, lay});
}

void Renderer::PopClip() {
    if (!rt || clipStack.empty()) return;
    rt->PopLayer();
    ClipEntry e = clipStack.back();
    clipStack.pop_back();
    if (e.geom) e.geom->Release();
    if (e.layer) e.layer->Release();
}
