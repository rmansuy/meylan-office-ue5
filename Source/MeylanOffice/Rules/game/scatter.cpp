#include "game/scatter.h"

#include <algorithm>
#include <cmath>

#include "game/dice.h"

std::vector<int> Scatter::points(const NavGrid& grid, const std::vector<Box>& roofs, float lowest, std::size_t most, float between) {
    std::vector<int> found;
    Dice dice;
    for (int i = 0; i < 2000 && found.size() < most; ++i) {
        const int point = static_cast<int>(dice.below(grid.size()));
        const Vec3 at = grid.position(point);
        const bool inside = at.y > lowest && std::any_of(roofs.begin(), roofs.end(), [&](const Box& box) {
            return box.min.y > at.y + 2 && box.min.x < at.x && box.max.x > at.x && box.min.z < at.z && box.max.z > at.z;
        });
        const bool alone = std::none_of(found.begin(), found.end(), [&](int other) {
            const Vec3 way = grid.position(other) - at;
            return std::sqrt(dot(way, way)) < between;
        });
        if (inside && alone) found.push_back(point);
    }
    return found;
}
