#pragma once

#include "core/vec3.h"

enum class PickupKind { FirstAid, Ammo, Vest, Grenades, Shotgun, MachineGun, Axe, Count };

// Something useful that the player may take, in the building or around it. The weapons only wait there in a deathmatch:
// otherwise the player already has them.
struct PickupPlace {
    PickupKind kind;
    Vec3 base;      // on the floor, or on a piece of furniture
    float yaw = 0;  // where its front looks
};
