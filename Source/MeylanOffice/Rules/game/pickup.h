#pragma once

#include "core/vec3.h"

enum class PickupKind { FirstAid, Ammo, Vest, Grenades, Count };

// Something useful that the player may take, in the building or around it.
struct PickupPlace {
    PickupKind kind;
    Vec3 base;      // on the floor, or on a piece of furniture
    float yaw = 0;  // where its front looks
};
