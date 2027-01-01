#pragma once

#include <optional>

#include "game/arsenal.h"

// What a player asks for during one frame.
struct Controls {
    float strafe = 0;   // -1 left, +1 right
    float advance = 0;  // -1 backward, +1 forward
    float turn = 0;     // radians to the right
    float look_up = 0;  // radians upwards
    bool jump = false;
    bool run = false;
    bool shoot = false;
    bool reload = false;
    bool grenade = false;  // throws one
    std::optional<WeaponKind> take;
    int next_weapon = 0;  // +1 or -1: the one after, or before
    bool restart = false;
};
