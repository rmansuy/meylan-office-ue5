#pragma once

#include "core/vec3.h"

// A soft light that stays in its room: an LED panel, or the sun bounced by the floor.
struct RoomLight {
    enum class Kind { Panel, Bounce };  // a panel shines downwards, a bounce upwards

    Kind kind = Kind::Panel;
    Vec3 center;
    float half_x = 0, half_z = 0;
    float power = 1;
    Vec3 min, max;  // the room: nothing is lit outside
    // Over how many metres the light fades before the sides -x, -z, +x and +z of the room. More than 0
    // where the side is not a wall: the room goes on, but it is too crooked for a single box.
    float fades[4] = {};
};
