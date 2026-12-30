#pragma once

#include "game/arsenal.h"
#include "game/hacker_spec.h"

// How an armed hacker shoots at the player: they stop, aim, shoot a few times, then walk again.
struct HackerGun {
    WeaponKind weapon;  // for the look and the sound
    float range;        // metres
    float aiming;       // seconds before the first shot: the time to hide
    int burst;          // shots in a row
    float between;      // seconds between them
    float rest_low, rest_high;  // seconds before aiming again
    int pellets;        // in each shot
    float spread;       // how far from the middle they go, in metres at one metre
    int damage;         // of each pellet, out of 100

    static const HackerGun& of(HackerKind kind);
};
