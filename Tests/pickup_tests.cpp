// What the player may take: first aid, ammunition, vests and grenades.

#include <array>
#include <cmath>

#include "game/game.h"
#include "game/nav_grid.h"
#include "game/sound_director.h"
#include "support.h"
#include "tests.h"

namespace {

void wait(Health& health, float seconds) {
    for (float t = 0; t < seconds; t += kStep) health.update(kStep);
}

void only_first_aid_heals_all() {
    Health health;
    health.hurt(70, {});
    wait(health, 20);
    CHECK(health.left() == Health::kAlone);
    health.heal();
    CHECK(health.left() == Health::kFull);
    health.hurt(20, {});
    wait(health, 20);
    CHECK(health.left() == 80);  // above the half, it stays as it is
    health.hurt(200, {});
    health.heal();
    CHECK(health.down());  // too late
}

void vest_takes_the_shots_first() {
    Health health;
    health.put_on_vest();
    health.hurt(50, {});
    CHECK(health.left() == 100 && health.vest() == 25 && health.wounds() == 1);
    health.hurt(40, {});
    CHECK(health.left() == 85 && health.vest() == 0);
}

void empty(Arsenal& arsenal) {
    for (int i = 0; i < 60 * 120 && !arsenal.out_of_ammo(); ++i) arsenal.update({.shoot = i % 2 == 0, .reload = true}, kStep);
}

void ammunition_ends() {
    Arsenal arsenal;
    CHECK(arsenal.spare() < 0 && arsenal.needs_ammo());  // the pistol never ends
    arsenal.update({.take = WeaponKind::Shotgun}, kStep);
    for (int i = 0; i < 60; ++i) arsenal.update({}, kStep);
    CHECK(arsenal.rounds() == 1 && arsenal.spare() == Arsenal::ammo(WeaponKind::Shotgun).first);
    empty(arsenal);
    CHECK(arsenal.out_of_ammo());
    const int before = arsenal.reloads();
    for (int i = 0; i < 120; ++i) CHECK(!arsenal.update({.shoot = true, .reload = true}, kStep));
    CHECK(arsenal.reloads() == before && !arsenal.reloading());
    arsenal.start_wave(1);
    CHECK(arsenal.out_of_ammo());  // the same wave
    arsenal.start_wave(2);
    CHECK(arsenal.spare() == Arsenal::ammo(WeaponKind::Shotgun).each_wave);
    for (int i = 0; i < 20; ++i) arsenal.find_ammo();
    CHECK(arsenal.spare() == Arsenal::ammo(WeaponKind::Shotgun).most && !arsenal.needs_ammo());
}

// What is left in the magazine of the machine gun is not lost.
void reloading_takes_what_is_missing() {
    Arsenal arsenal;
    arsenal.update({.take = WeaponKind::MachineGun}, kStep);
    for (int i = 0; i < 60; ++i) arsenal.update({}, kStep);
    for (int i = 0; i < 120; ++i) arsenal.update({.shoot = true}, kStep);
    const int shot = 100 - arsenal.rounds(), spare = arsenal.spare();
    CHECK(shot > 10);
    arsenal.update({.reload = true}, kStep);
    for (int i = 0; i < 240; ++i) arsenal.update({}, kStep);
    CHECK(arsenal.rounds() == 100 && arsenal.spare() == spare - shot);
}

void grenades_found_are_kept() {
    Grenades grenades;
    grenades.find();
    CHECK(grenades.left() == 5 && !grenades.needs_more());
    grenades.start_wave(2);
    CHECK(grenades.left() == 5);
}

void comes_back_two_waves_later() {
    Pickups pickups({{PickupKind::Ammo, {}}});
    pickups.update(1, kStep);
    CHECK(pickups.there(0) && !pickups.news());
    pickups.take(0);
    CHECK(!pickups.there(0) && pickups.news() == PickupKind::Ammo && pickups.taken() == 1);
    pickups.update(2, 10);
    CHECK(!pickups.there(0) && !pickups.news());
    pickups.update(3, kStep);
    CHECK(pickups.there(0));
}

// Each one of the map: the player can walk there, sees it, and takes it if it is needed.
void all_can_be_taken() {
    Level level = meylan();
    std::array<int, static_cast<std::size_t>(PickupKind::Count)> count{};
    const std::vector<Box> solids = level.solids();
    const NavGrid grid(solids, *level.lolo, level.walk_areas);
    level.player_drop = 0;
    const std::vector<PickupPlace> places = level.pickups;
    for (const PickupPlace& item : places) {
        ++count[static_cast<std::size_t>(item.kind)];
        for (const Box& wall : solids) CHECK(!wall.overlaps(item.base + Vec3{-0.15f, 0.03f, -0.15f}, item.base + Vec3{0.15f, 0.25f, 0.15f}));
        // On a table, the floor is below.
        int near = -1;
        for (float down = 0; near < 0 && down < 1.2f; down += 0.2f) near = grid.nearest(item.base - Vec3{0, down, 0});
        CHECK(near >= 0);
        if (near < 0) continue;
        level.player_start = grid.position(near);
        const Vec3 way = item.base - level.player_start;
        level.player_yaw = std::atan2(way.x, -way.z);
        level.pickups = {item};
        Game game(level);
        SoundDirector sounds;
        sounds.listen(game, kStep, false);
        Controls look;
        look.look_up = std::atan2(way.y + 0.12f - 1.65f, std::hypot(way.x, way.z));  // straight at it
        if (item.kind == PickupKind::FirstAid) {
            play(game, look, kStep);
            CHECK(game.pickup_in_sight() == 0u && game.pickups().taken() == 0);  // in good health
            continue;
        }
        game.update(look, kStep);
        CHECK(game.pickups().taken() == 1 && !game.pickup_in_sight());
        CHECK(!sounds.listen(game, kStep, false).empty());
        if (item.kind == PickupKind::Vest) CHECK(game.health().vest() == Health::kVest);
        if (item.kind == PickupKind::Grenades) CHECK(game.grenades().left() == 5);
        Controls again;
        again.restart = true;
        game.update(again, kStep);
        CHECK(game.pickups().taken() == 0 && game.pickups().there(0) && game.health().vest() == 0);
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(PickupKind::Shotgun); ++i) CHECK(count[i] >= 2);  // the weapons are for a deathmatch
}

}  // namespace

void pickup_tests() {
    only_first_aid_heals_all();
    vest_takes_the_shots_first();
    ammunition_ends();
    reloading_takes_what_is_missing();
    grenades_found_are_kept();
    comes_back_two_waves_later();
    all_can_be_taken();
}
