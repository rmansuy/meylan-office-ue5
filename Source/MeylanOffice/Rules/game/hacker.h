#pragma once

#include <cstdint>

#include "game/character.h"
#include "game/hacker_spec.h"
#include "game/route.h"

// One of those who want Lolo. Only data: the Mission makes them move.
struct Hacker {
    HackerKind kind = HackerKind::Regular;
    Character body;
    int number = 0;  // from the beginning of the game
    float speed = 0;
    int health = 0;     // out of the one of its kind
    float hurt = 0;     // 1 just after being hit, then down to 0
    float stunned = 0;  // seconds before moving again
    float grabbing = 0; // seconds spent holding Lolo, who struggles
    float fallen = 0;   // seconds since the death
    bool carries_lolo = false;
    int shaken = 0;     // damage taken since they carry Lolo

    // When nobody knows where Lolo is: the hiding place to look into, and the ones already seen.
    std::size_t searching = 0;
    std::uint32_t searched = 0;
    Route route;
    float looking = 0;  // seconds to look around, without moving

    const HackerSpec& spec() const { return HackerSpec::of(kind); }
    bool alive() const { return health > 0; }
};
