#pragma once
#include "common.h"

struct Renderer {
    ID2D1Factory* factory = nullptr;
    IDWriteFactory* dw = nullptr;
    IWICImagingFactory* wic = nullptr;
    ID2D1HwndRenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;

    IDWriteTextFormat* fTiny = nullptr;
    IDWriteTextFormat* fTinyTrack = nullptr;
    IDWriteTextFormat* fSmall = nullptr;
    IDWriteTextFormat* fBody = nullptr;
    IDWriteTextFormat* fLabel = nullptr;
    IDWriteTextFormat* fH3 = nullptr;
    IDWriteTextFormat* fH2 = nullptr;
    IDWriteTextFormat* fTitle = nullptr;
    IDWriteTextFormat* fLogo = nullptr;
    IDWriteTextFormat* fHero = nullptr;

    IDWriteTextFormat* icSm = nullptr;
    IDWriteTextFormat* ic = nullptr;
    IDWriteTextFormat* icLg = nullptr;
    IDWriteTextFormat* icXl = nullptr;

    IDWriteInlineObject* ellipsis = nullptr;

    std::unordered_map<ws, ID2D1Bitmap*> bmps;
    std::unordered_map<ws, int> bmpFail;
    std::unordered_map<ws, ID2D1Bitmap*> resIcons;
    std::unordered_map<ws, bool> resFail;
    std::unordered_map<ws, ID2D1Bitmap*> shellIcons;
    std::unordered_map<ws, bool> shellFail;
    std::unordered_map<int, ID2D1Bitmap*> platformIcons;
    std::unordered_map<int, bool> platformTried;
    struct ClipEntry {
        ID2D1RoundedRectangleGeometry* geom = nullptr;
        ID2D1Layer* layer = nullptr;
    };
    std::vector<ClipEntry> clipStack;

    float dpi = 96.0f;

    bool Init();
    bool Ensure(HWND hwnd, int pxW, int pxH);
    void DropTarget();
    void ClearCoverCache();

    void Begin(const D2D1_COLOR_F& clearColor);
    bool End();

    void Brush(const D2D1_COLOR_F& c);
    void Fill(D2D1_RECT_F rc, const D2D1_COLOR_F& c);
    void FillRound(D2D1_RECT_F rc, float radius, const D2D1_COLOR_F& c);
    void StrokeRound(D2D1_RECT_F rc, float radius, const D2D1_COLOR_F& c, float width = 1.0f);
    void Circle(float cx, float cy, float radius, const D2D1_COLOR_F& c);
    void StrokeCircle(float cx, float cy, float radius, const D2D1_COLOR_F& c, float width = 1.0f);
    void Line(float x1, float y1, float x2, float y2, const D2D1_COLOR_F& c, float width = 1.0f);
    void VGrad(D2D1_RECT_F rc, uint32_t top, uint32_t bottom);
    void HGrad(D2D1_RECT_F rc, uint32_t left, uint32_t right);

    void Text(const ws& s, IDWriteTextFormat* fmt, D2D1_RECT_F rc, const D2D1_COLOR_F& c,
              DWRITE_TEXT_ALIGNMENT ta = DWRITE_TEXT_ALIGNMENT_LEADING,
              DWRITE_PARAGRAPH_ALIGNMENT pa = DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    void TextW(const ws& s, IDWriteTextFormat* fmt, D2D1_RECT_F rc, const D2D1_COLOR_F& c,
               DWRITE_TEXT_ALIGNMENT ta = DWRITE_TEXT_ALIGNMENT_LEADING);
    void Icon(const ws& glyph, IDWriteTextFormat* fmt, D2D1_RECT_F rc, const D2D1_COLOR_F& c);
    float Measure(const ws& s, IDWriteTextFormat* fmt);

    ID2D1Bitmap* Cover(const ws& id);
    void ForgetCover(const ws& id);
    void DrawCoverImg(ID2D1Bitmap* bmp, D2D1_RECT_F rc, float radius);
    void DrawBitmapFit(ID2D1Bitmap* bmp, D2D1_RECT_F rc);

    ID2D1Bitmap* ResourceIcon(const ws& name);
    ID2D1Bitmap* ShellIcon(const ws& path);
    ID2D1Bitmap* PlatformIcon(Src src);
    ID2D1Bitmap* ExplorerIcon();

    void PushRoundClip(D2D1_RECT_F rc, float radius);
    void PopClip();
};
