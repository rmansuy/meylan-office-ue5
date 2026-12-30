#pragma once

#include "core/vec3.h"
#include "game/arsenal.h"

// A bullet or a pellet of a hacker, on its way to the player.
struct Gunshot {
    Vec3 from;
    Vec3 direction;  // of length 1
    int damage = 0;
    int hacker = 0;  // the number of the one who shoots
    WeaponKind weapon = WeaponKind::Pistol;
    Vec3 to = {};    // where it ends: the Game knows it, not the Mission
};
