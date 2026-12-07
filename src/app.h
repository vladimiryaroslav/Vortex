#pragma once
#include "common.h"
#include "config.h"
#include "render.h"

#define WM_APP_SCAN_DONE (WM_APP + 1)

enum class View { Library = 0, Favorites = 1, Settings = 2 };

struct HitRects {
    D2D1_RECT_F search{}, searchClear{}, scan{};
    D2D1_RECT_F bMin{}, bMax{}, bClose{};
    D2D1_RECT_F navLib{}, navFav{}, navSet{};
    D2D1_RECT_F addFolder{}, rescan{}, addGame{}, clearCovers{}, openData{};
    D2D1_RECT_F emptyAdd{}, emptyScan{};
    std::vector<std::pair<D2D1_RECT_F, int>> chips;
    std::vector<std::pair<D2D1_RECT_F, int>> sources;
    std::vector<std::pair<D2D1_RECT_F, int>> cards;
    std::vector<std::pair<D2D1_RECT_F, int>> menu;
    std::vector<std::pair<D2D1_RECT_F, int>> rootDel;
    std::vector<std::pair<D2D1_RECT_F, int>> unhide;
    D2D1_RECT_F xboxOk{};
    D2D1_RECT_F xboxCard{};
};

struct App {
    HWND hwnd = nullptr;
    Renderer r;
    Config cfg;

    std::vector<Game> games;
    std::mutex mu;
    std::vector<Game> pending;
    std::vector<ws> pendingXbox;
    ws pendingSummary;
    int pendingGen = 0;
    std::atomic<int> scanGen{0};
    std::atomic<bool> scanning{false};
    ws summary;
    std::chrono::steady_clock::time_point lastScan{};

    std::vector<ws> xboxGames;
    std::vector<ws> xboxShown;
    bool xboxModal = false;

    float W = 0, H = 0;
    View view = View::Library;
    ws query;
    bool searchFocus = false;
    size_t caret = 0;
    int filter = 0;
    int selected = -1;

    float scroll = 0, scrollTarget = 0, maxScroll = 0;
    int hoverCard = -1;
    float hoverT = 0;
    float mouseX = -200, mouseY = -200;
    bool cursorHand = false;
    bool mouseTracking = false;

    bool menuOpen = false;
    float menuX = 0, menuY = 0;
    float menuW = 248, menuH = 0;
    int menuGame = -1;

    ws toastText;
    float toastT = 0;
    bool toastErr = false;

    ULONGLONG caretClock = 0;
    bool caretOn = true;

    float spin = 0;
    bool dirty = true;
    bool quit = false;

    std::vector<int> visible;
    HitRects hits;

    int lastCols = 1;
    float lastGridTop = 0;
    float lastViewportH = 0;

    void Init();
    void StartScan();
    void ApplyScan(std::vector<Game>&& gs, const ws& sum, std::vector<ws>&& xbox);
    void Launch(int idx);
    void ShowInFolder(int idx);
    void ToggleFavorite(int idx);
    void HideGame(int idx);
    void Unhide(size_t hiddenIdx);
    void SaveAll();
    void ToastMsg(const ws& text, bool err = false);
    int IdxById(const ws& id) const;
    bool IsHidden(const ws& id) const;
    void SetView(int v);
    void QueueCovers();
    void AddManualGame(const ws& name, const ws& exe);
};
