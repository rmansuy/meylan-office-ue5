#include "game/route.h"

void Route::choose(const std::vector<Place>& corners, const NavGrid::Field& to_goal, int from, float longer, Dice& dice) {
    by_ = nullptr;
    const auto here = static_cast<std::size_t>(from);
    std::size_t known = 0;
    for (const Place& corner : corners) {
        const float way = corner.distances[here] + to_goal[static_cast<std::size_t>(corner.point)];
        if (way > to_goal[here] + longer || corner.distances[here] < 2) continue;
        if (dice.below(++known) == 0) by_ = &corner;  // each of them has the same chance
    }
}
