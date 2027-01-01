#pragma once

#include <vector>

#include "game/box.h"
#include "game/nav_grid.h"

// Places all over the building, far enough from each other. They do not change from one game to the next.
class Scatter {
public:
    // roofs: a place is under one of them. lowest: not below this height, in metres.
    static std::vector<int> points(const NavGrid& grid, const std::vector<Box>& roofs, float lowest, std::size_t most, float between);
};
