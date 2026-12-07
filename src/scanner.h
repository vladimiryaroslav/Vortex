#pragma once
#include "common.h"

namespace scan {

struct Result {
    std::vector<Game> games;
    std::vector<ws> xbox;   // detected Xbox/UWP installs (not supported, not added)
    ws summary;
};

Result Run(const std::vector<ws>& extraRoots, const std::atomic<int>* gen, int myGen);

} // namespace scan
