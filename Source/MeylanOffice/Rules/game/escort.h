#pragma once

#include <optional>
#include <vector>

#include "core/vec3.h"
#include "game/character.h"
#include "game/nav_grid.h"

// Around the one who carries Lolo: each of the others has a place, and walks there.
class Escort {
public:
    // rank: 0 for the first of them. threat: where the player is, if they know it: the first three
    // stand in between, the next ones on the sides. Otherwise, they are all around.
    static Vec3 place(const Character& kidnapper, int rank, std::optional<Vec3> threat);

    // The points to walk there, the next one last; empty once there, or if the place is too far.
    static std::vector<int> way(const NavGrid& grid, int from, const Character& kidnapper, Vec3 place, const std::vector<int>& taken);

    static constexpr float kAround = 5.0f;  // metres on foot: further, they first run to the kidnapper
};
