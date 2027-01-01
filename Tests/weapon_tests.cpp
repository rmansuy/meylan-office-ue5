// The three weapons: magazines, reloading, changing and damage.

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "game/arsenal.h"
#include "game/debris.h"
#include "game/game.h"
#include "game/mission.h"
#include "looks/broken_pane.h"
#include "looks/machine_gun_model.h"
#include "looks/shotgun_model.h"
#include "looks/weapon_model.h"
#include "support.h"
#include "tests.h"

namespace {

// Shots that leave during these seconds. clicking: the trigger is released between two frames.
int shots(Arsenal& arsenal, float seconds, bool clicking) {
    int count = 0;
    bool down = false;
    for (float t = 0; t < seconds; t += kStep) {
        down = !clicking || !down;
        count += arsenal.update({.shoot = down}, kStep);
    }
    return count;
}

void wait(Arsenal& arsenal, float seconds) {
    for (float t = 0; t < seconds; t += kStep) arsenal.update({}, kStep);
}

void take(Arsenal& arsenal, WeaponKind kind) {
    arsenal.update({.take = kind}, kStep);
    wait(arsenal, 0.6f);
    CHECK(arsenal.kind() == kind && arsenal.lowered() == 0);
}

void pistol_has_seven_shots() {
    Arsenal arsenal;
    CHECK(arsenal.kind() == WeaponKind::Pistol && arsenal.rounds() == 7);
    CHECK(shots(arsenal, 2, false) == 1);  // one for each click
    wait(arsenal, 0.1f);
    CHECK(shots(arsenal, 5, true) == 6 && arsenal.rounds() == 0);
    CHECK(arsenal.clicks() > 0 && !arsenal.reloading());  // empty: the player must reload

    arsenal.update({.reload = true}, kStep);
    CHECK(arsenal.reloading() && arsenal.reloads() == 1);
    CHECK(shots(arsenal, 0.5f, true) == 0 && arsenal.lowered() > 0.5f);
    wait(arsenal, 1);
    CHECK(!arsenal.reloading() && arsenal.rounds() == 7 && arsenal.lowered() == 0);
    arsenal.update({.reload = true}, kStep);  // already full
    CHECK(!arsenal.reloading() && arsenal.reloads() == 1);
}

void shotgun_is_pumped_after_each_shot() {
    Arsenal arsenal;
    take(arsenal, WeaponKind::Shotgun);
    CHECK(shots(arsenal, kStep, true) == 1 && arsenal.rounds() == 0);
    wait(arsenal, 0.4f);
    CHECK(arsenal.reloading());  // alone
    CHECK(shots(arsenal, 0.4f, true) == 0);
    wait(arsenal, 0.6f);
    CHECK(arsenal.rounds() == 1);
    const int count = shots(arsenal, 6, true);
    CHECK(count >= 4 && count <= 6 && arsenal.clicks() == 0);
}

void machine_gun_has_a_hundred_shots() {
    Arsenal arsenal;
    take(arsenal, WeaponKind::MachineGun);
    CHECK(shots(arsenal, 0.4f, false) == 0 && arsenal.spin() > 0.8f);  // the barrels must turn first
    const float before = arsenal.turned();
    const int count = shots(arsenal, 1, false);  // the trigger is held
    CHECK(count >= 14 && count <= 17 && arsenal.turned() != before);
    CHECK(shots(arsenal, 15, false) == 100 - count && arsenal.rounds() == 0 && arsenal.clicks() == 1);
    arsenal.update({.reload = true}, kStep);
    wait(arsenal, 2.9f);
    CHECK(arsenal.rounds() == 100 && arsenal.spin() == 0);
}

void weapons_are_changed() {
    Arsenal arsenal;
    CHECK(shots(arsenal, kStep, true) == 1);
    take(arsenal, WeaponKind::MachineGun);
    arsenal.update({.next = 1}, kStep);  // after the last one, the first one
    CHECK(shots(arsenal, 0.3f, true) == 0);
    wait(arsenal, 0.6f);
    CHECK(arsenal.kind() == WeaponKind::Pistol && arsenal.rounds() == 6);  // as it was left
    arsenal.update({.next = -1}, kStep);
    wait(arsenal, 0.6f);
    CHECK(arsenal.kind() == WeaponKind::MachineGun);

    // Changing stops the reload, which is not done.
    take(arsenal, WeaponKind::Pistol);
    arsenal.update({.reload = true}, kStep);
    take(arsenal, WeaponKind::Shotgun);
    take(arsenal, WeaponKind::Pistol);
    CHECK(arsenal.rounds() == 6 && !arsenal.reloading());

    // Another choice while the weapons are being changed: the last one wins.
    arsenal.update({.take = WeaponKind::Shotgun}, kStep);
    wait(arsenal, 0.35f);
    take(arsenal, WeaponKind::MachineGun);
}

void damage_fits_the_weapon() {
    const auto damage = [](WeaponKind kind) { return Arsenal::spec(kind).damage; };
    const Damage pistol = damage(WeaponKind::Pistol), gun = damage(WeaponKind::MachineGun), pellet = damage(WeaponKind::Shotgun);
    CHECK(pistol.at(30, true) >= 100 && pistol.at(30, false) == 50);
    CHECK(gun.at(30, false) < pistol.at(30, false) / 2 + 1 && gun.at(30, true) < 100);
    const int pellets = Arsenal::spec(WeaponKind::Shotgun).pellets;
    CHECK(pellet.at(2, false) * pellets >= 150);   // close: one shot, even with some pellets lost
    CHECK(pellet.at(20, false) * pellets < 50);    // far: hardly anything
    CHECK(pellet.at(8, false) < pellet.at(4, false) && pellet.at(8, false) > pellet.at(15, false));

    // On a hacker.
    const auto shots_to_kill = [&](WeaponKind kind, bool head) {
        Mission mission(meylan());
        while (mission.hackers().empty()) mission.update(1.0f / 30);
        const Vec3 from = mission.hackers()[0].body.feet() + Vec3{0, head ? 1.65f : 1.0f, 1};
        int count = 0;
        while (mission.hackers()[0].alive() && count < 50) {
            ++count;
            mission.shoot(from, {0, 0, -1}, 9, damage(kind));
        }
        return count;
    };
    CHECK(shots_to_kill(WeaponKind::Pistol, false) == 2 && shots_to_kill(WeaponKind::Pistol, true) == 1);
    CHECK(shots_to_kill(WeaponKind::MachineGun, false) == 5 && shots_to_kill(WeaponKind::MachineGun, true) == 2);
}

void game_uses_the_weapons() {
    Game game(office());
    play(game, {}, 1);
    Controls controls;
    controls.take = WeaponKind::Shotgun;
    play(game, controls, 0.7f);
    controls.shoot = true;
    game.update(controls, kStep);
    CHECK(game.shots() == 1 && game.impacts().size() > 1);  // each pellet leaves its mark
    CHECK(game.impacts().size() <= 9);
    play(game, {}, 0.7f);
    CHECK(WeaponModel(game).pump_back() > 0 && WeaponModel(game).kind() == WeaponKind::Shotgun);

    Controls restart;
    restart.restart = true;
    game.update(restart, kStep);
    CHECK(game.arsenal().kind() == WeaponKind::Pistol && game.arsenal().rounds() == 7);
}

void machine_gun_has_barrels_that_turn() {
    const MachineGunModel still(0), turned(1);
    CHECK(still.parts().size() == turned.parts().size() && !still.parts().empty());
    const Mat4 &a = still.parts().back().placement, &b = turned.parts().back().placement;
    CHECK(std::abs(a.m[0] - b.m[0]) > 0.4f);
    CHECK(std::filesystem::exists("Content/Arsenal/minigun/SM_barrels.uasset") && still.parts().back().mesh == turned.parts().back().mesh);
    CHECK(a.m[13] == b.m[13] && a.m[14] == b.m[14] && b.m[10] == 1);  // around their own axis
}

void shotgun_has_a_pump_that_moves() {
    const ShotgunModel closed(0), pulled(1);
    CHECK(closed.parts().size() == pulled.parts().size() && !closed.parts().empty());
    CHECK(pulled.parts().back().placement.m[14] > closed.parts().back().placement.m[14] + 0.05f);
}

// A room cut by a window, with a steel plate behind it.
Level room_with_a_window() {
    Level level;
    level.boxes = {{{-9, -1, -9}, {9, 0, 9}, {}}, {{-9, 0, -8.2f}, {9, 3, -8}, {0.5f, 0.5f, 0.5f}}, {{-2, 0, -3.05f}, {2, 3, -3}, {0.8f, 0.9f, 0.95f}}};
    level.boxes[1].surface.metallic = 1;
    level.boxes[2].glass = true;
    return level;
}

void windows_break() {
    Game game(room_with_a_window());
    play(game, {}, 0.5f);
    Controls walk;
    walk.advance = 1;
    play(game, walk, 2);
    CHECK(game.feet().z > -3);  // stopped by the glass
    Controls shoot;
    shoot.shoot = true;
    game.update(shoot, kStep);
    CHECK(game.broken().size() == 1 && game.hits().size() == 2);
    if (game.hits().size() != 2) return;
    CHECK(game.hits()[0].kind == HitKind::Glass && game.hits()[0].pane && game.hits()[0].out.z == 1);
    CHECK(game.hits()[1].kind == HitKind::Metal && std::abs(game.hits()[1].place.z + 8) < 0.01f);  // the bullet goes on
    CHECK(game.impacts().size() == 1 && game.impacts()[0].kind == HitKind::Metal);  // no mark on what is gone
    game.update({}, kStep);
    CHECK(game.hits().empty());
    play(game, walk, 1);
    CHECK(game.feet().z < -4);
    Controls restart;
    restart.restart = true;
    game.update(restart, kStep);
    CHECK(game.broken().empty() && game.solids().size() == 3);

    const BrokenPane left(game.level().boxes[2]);
    CHECK(left.triangles().size() > 100);
    for (const ModelVertex& v : left.triangles())
        CHECK(std::abs(v.position.x) <= 2.001f && v.position.y >= -0.001f && v.position.y <= 3.001f && std::abs(v.position.z + 3.025f) < 0.001f);
}

void hits_know_what_they_touch() {
    Box box{{0, 0, 0}, {1, 1, 1}, {0.2f, 0.3f, 0.4f}};
    const Vec3 down{0.6f, -0.8f, 0};
    const auto kind = [&] { return Hit::on(box, {0.5f, 1, 0.5f}, down).kind; };
    CHECK(Hit::on(box, {0.5f, 1, 0.5f}, down).out.y == 1 && Hit::on(box, {0, 0.5f, 0.5f}, down).out.x == -1);
    CHECK(kind() == HitKind::Dust);
    box.surface.relief = Relief::Wood;
    CHECK(kind() == HitKind::Wood);
    box.surface.relief = Relief::Grass;
    CHECK(kind() == HitKind::Earth);
    box.surface = {};
    box.surface.glow = Glow::Code;
    CHECK(kind() == HitKind::Metal);
}

void debris_fly_and_fall() {
    Game game(room_with_a_window());
    Debris debris;
    play(game, {}, 0.5f);
    const auto step = [&](const Controls& controls, int times) {
        for (int i = 0; i < times; ++i) {
            game.update(controls, kStep);
            debris.follow(game, kStep);
        }
    };
    const auto count = [&](Debris::Look look) {
        return std::count_if(debris.pieces().begin(), debris.pieces().end(), [&](const Debris::Piece& piece) { return piece.look == look; });
    };
    step({}, 1);
    CHECK(debris.pieces().empty());
    Controls shoot;
    shoot.shoot = true;
    step(shoot, 1);
    CHECK(count(Debris::Look::Shard) >= 20 && count(Debris::Look::Spark) > 5 && count(Debris::Look::Case) == 1 && count(Debris::Look::Chip) == 0);
    for (int i = 0; i < 180; ++i) {
        step({}, 1);
        for (const Debris::Piece& piece : debris.pieces()) CHECK(piece.look == Debris::Look::Puff || piece.place.y > -0.1f);
    }
    CHECK(count(Debris::Look::Spark) == 0 && count(Debris::Look::Puff) == 0);
    for (const Debris::Piece& piece : debris.pieces()) CHECK(piece.still && piece.place.y < 0.05f);  // on the floor
    step({}, 700);
    CHECK(debris.pieces().empty());

    // The shotgun gives a shell once the pump is pulled; a new game cleans the floor.
    Controls take;
    take.take = WeaponKind::Shotgun;
    step(take, 60);
    step(shoot, 1);
    CHECK(count(Debris::Look::Shell) == 0 && count(Debris::Look::Puff) >= 3);
    step({}, 60);
    CHECK(count(Debris::Look::Shell) == 1);
    Controls restart;
    restart.restart = true;
    step(restart, 1);
    CHECK(debris.pieces().empty());

    // Many shots: there is a limit.
    take.take = WeaponKind::MachineGun;
    step(take, 60);
    for (int i = 0; i < 400; ++i) {
        step(shoot, 1);
        CHECK(debris.pieces().size() <= 1300);
    }
    CHECK(count(Debris::Look::Case) > 40);
}

}  // namespace

void weapon_tests() {
    pistol_has_seven_shots();
    shotgun_is_pumped_after_each_shot();
    machine_gun_has_a_hundred_shots();
    weapons_are_changed();
    damage_fits_the_weapon();
    game_uses_the_weapons();
    shotgun_has_a_pump_that_moves();
    machine_gun_has_barrels_that_turn();
    windows_break();
    hits_know_what_they_touch();
    debris_fly_and_fall();
}
