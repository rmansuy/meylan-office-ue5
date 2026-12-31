#pragma once

#include <optional>
#include <vector>

#include "core/vec3.h"
#include "game/box.h"
#include "game/dice.h"
#include "game/nav_grid.h"

// A place close by where the player cannot see a hacker: behind a corner, or crouched behind a
// piece of furniture.
class Cover {
public:
    // from: a point of the grid. eyes: of the player. size: of the hacker. taken: where the others hide.
    static std::optional<Cover> find(const NavGrid& grid, const std::vector<Box>& walls, int from, Vec3 eyes,
                                     float size, const std::vector<Vec3>& taken, Dice& dice);

    int point() const { return point_; }
    bool low() const { return low_; }  // hidden only when crouched; they stand to shoot
    // The points to go by, the next one last.
    const std::vector<int>& way_in() const { return way_in_; }
    const std::vector<int>& way_out() const { return way_out_; }  // to see the player again; empty if low

private:
    int point_ = 0;
    bool low_ = false;
    std::vector<int> way_in_, way_out_;
};
