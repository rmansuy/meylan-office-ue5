// Tests of the game rules, without Unreal. Run them with tools/test.sh.

#include <cstdio>

#include "support.h"
#include "tests.h"

int main() {
    player_tests();
    map_tests();
    mission_tests();
    weapon_tests();
    sound_tests();
    looks_tests();
    gunfire_tests();
    menu_tests();
    gore_tests();
    flood_tests();
    tactics_tests();
    grenade_tests();
    hunt_tests();
    spectator_tests();
    daylight_tests();
    ride_tests();
    wreckage_tests();
    pickup_tests();
    players_tests();
    network_tests();
    deathmatch_tests();
    std::printf(failures() ? "%d check(s) failed\n" : "All tests passed\n", failures());
    return failures() ? 1 : 0;
}
