#pragma once

#include <vector>

#include "core/vec3.h"
#include "game/box.h"

// What the walls do to the sounds: the echo around somebody, and what is behind a wall.
class Acoustics {
public:
    enum class Place { Outside, Room, Hall };  // Hall: large and closed, like the entrance or the car park

    static Place around(const std::vector<Box>& walls, Vec3 ears);
    // How much the walls and the floors between two points stop a sound: 0 nothing, 1 as much as possible.
    static float muffled(const std::vector<Box>& walls, Vec3 from, Vec3 ears);
};
