#pragma once

#include <cstdint>
#include <vector>

#include "game/character.h"
#include "game/hacker_gun.h"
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
    bool headless = false;  // by the axe or the shotgun
    bool carries_lolo = false;
    int shaken = 0;     // damage taken since they carry Lolo

    // When nobody knows where Lolo is: the spot to look into, and the ones already seen.
    std::size_t searching = 0;
    std::uint64_t searched = 0;
    Route route;
    float looking = 0;  // seconds to look around, without moving
    float look_time = 0;  // how long it lasts
    float facing = 0;     // where they looked before

    // Against the players.
    int against = -1;     // the number of the one they fight; -1: nobody
    float choosing = 0;   // seconds before they may choose another one
    enum class Tactic { None, ToCover, Covered, Peeking };
    Tactic tactic = Tactic::None;
    std::vector<int> path;     // to the cover, then out of it
    std::vector<int> way_out;  // of the cover
    bool low = false;       // the cover hides them only when they crouch
    float crouch = 0;       // 0 standing, 1 crouched
    float waiting = 0;      // seconds before leaving the cover
    float unhurried = 0;    // seconds before they may run for cover again
    float regroup = 0;      // seconds before choosing their place again, around the one who carries Lolo
    bool shields = false;   // stays between the player and the kidnapper, without stopping to shoot
    float hunting = 0;      // seconds to go where the player was seen or heard

    // Only for the ones with a gun.
    bool armed = false;
    bool sees_player = false;
    float glance = 0;   // seconds before looking for the player again
    float aiming = 0;   // seconds spent aiming
    int bullets = 0;    // left to shoot in a row
    float ready = 0.5f; // seconds before the next shot, or before aiming again
    float flash = 0;    // 1 just after a shot, then quickly down to 0
    Vec3 target;        // where they aim: it follows the player, a little late, and stays where the player hid

    float lower() const { return 0.65f * crouch; }  // metres, for somebody of the usual size
    const HackerGun& gun() const { return HackerGun::of(kind); }
    bool shooting() const { return aiming > 0 || bullets > 0; }  // standing, the gun in front of them
    const HackerSpec& spec() const { return HackerSpec::of(kind); }
    bool alive() const { return health > 0; }
};
