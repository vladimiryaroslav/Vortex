#pragma once
#include "common.h"

struct Config {
    std::vector<ws> roots;
    std::vector<ws> favIds;
    std::vector<std::pair<ws, ws>> hidden;   // id, display name
    struct Manual { ws name, exe, dir; };
    std::vector<Manual> manual;
    int wx = -1, wy = -1, ww = 1400, wh = 900;
    bool maxed = false;
    int view = 0;
};

ws DataDir();
ws CoversDir();
ws ConfigPath();
ws CachePath();
void EnsureDirs();

void ConfigLoad(Config& c);
void ConfigSave(const Config& c);

void CacheLoad(std::vector<Game>& g);
void CacheSave(const std::vector<Game>& g);
