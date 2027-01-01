// The two axes, and the blood.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "game/blood.h"
#include "game/debris.h"
#include "game/game.h"
#include "game/sound_director.h"
#include "looks/axe_model.h"
#include "looks/weapon_model.h"
#include "support.h"
#include "tests.h"

namespace {

// The player starts there, already on the ground.
Game at(Vec3 place, float yaw = 0) {
    Level level = meylan();
    level.player_start = place;
    level.player_yaw = yaw;
    level.player_drop = 0;
    return Game(level);
}

// Close to where the hackers pass: their ways change with the map.
std::vector<Vec3> where_they_pass() {
    std::vector<Vec3> places;
    for (const Vec3 place : {Vec3{-12.6f, 0.05f, -3}, Vec3{-12.6f, 0.05f, -1}, Vec3{4.8f, 0.05f, -3}, Vec3{6, 0.05f, -5}, Vec3{6, 0.05f, -1.5f}}) {
        Game game = at(place);
        bool close = false;
        while (!close && game.elapsed() < 30 && !game.health().down()) {
            game.update({}, 1.0f / 30);
            for (const Hacker& hacker : game.mission()->hackers()) {
                const Vec3 way = hacker.body.feet() - game.feet();
                close = close || dot(way, way) < 9;
            }
        }
        if (close) places.push_back(place);
    }
    if (places.empty()) throw std::runtime_error("no hacker comes close to the player");
    return places;
}

void axe_must_be_found() {
    Arsenal arsenal;
    CHECK(!arsenal.has(WeaponKind::Axe) && arsenal.has(WeaponKind::Pistol));
    arsenal.update({.take = WeaponKind::Axe}, kStep);
    arsenal.update({.next = -1}, kStep);  // the last one of those they have
    for (int i = 0; i < 60; ++i) arsenal.update({}, kStep);
    CHECK(arsenal.kind() == WeaponKind::MachineGun);

    const Level& level = meylan();
    CHECK(level.axe && level.lolo_axe);
    if (!level.axe) return;
    Game game = at(level.axe->base + Vec3{1.2f, 0, -1.25f});  // at the door of the closet: too far
    play(game, {}, 0.5f);
    CHECK(!game.arsenal().has(WeaponKind::Axe));
    Level alone = level;  // nobody else: the player may start anywhere
    alone.lolo.reset();
    alone.truck_path.clear();
    alone.player_drop = 0;
    alone.player_start = level.axe->base + Vec3{-0.75f, 0, -0.1f};  // on the other side of the wall
    Game outside(alone);
    outside.update({}, kStep);
    CHECK(!outside.arsenal().has(WeaponKind::Axe));

    Game close = at(level.axe->base + Vec3{0.8f, 0, -0.2f});
    play(close, {}, 1);
    CHECK(close.arsenal().kind() == WeaponKind::Axe && close.just_found_axe());
    play(close, {}, 6);
    CHECK(!close.just_found_axe());
    Controls again;
    again.restart = true;
    close.update(again, 0);
    CHECK(!close.arsenal().has(WeaponKind::Axe));  // hidden again
}

void axe_strikes_without_shooting() {
    Arsenal arsenal;
    arsenal.find(WeaponKind::Axe);
    int blows = 0;
    float first = 0;
    for (float t = 0; t < 0.6f; t += kStep) arsenal.update({}, kStep);
    CHECK(arsenal.kind() == WeaponKind::Axe && arsenal.swing() == 0);
    for (float t = 0; t < 3.2f; t += kStep)
        if (arsenal.update({.shoot = true, .reload = true}, kStep) && ++blows == 1) first = t;
    CHECK(first > 0.1f && first < 0.25f);  // the arms must go up first
    CHECK(blows == 5 && arsenal.swings() == 5 && arsenal.rounds() == 1 && arsenal.reloads() == 0);

    Game game = at(meylan().axe->base + Vec3{0.8f, 0, -0.2f}, 2);
    play(game, {}, 1);
    Controls hit;
    hit.shoot = true;
    float lowest = 0, highest = 0;
    for (int i = 0; i < 40; ++i) {
        game.update(hit, kStep);
        const WeaponModel model(game);
        lowest = std::max(lowest, model.wrist());
        highest = std::min(highest, model.wrist());
        CHECK(model.flash() == 0);
    }
    CHECK(lowest > 0.8f && highest < -0.3f);
    CHECK(game.shots() == 1 && game.impacts().empty());  // no mark of a bullet
}

void axe_kills() {
    CHECK(Arsenal::spec(WeaponKind::Axe).damage.body >= HackerSpec::of(HackerKind::Regular).health);
    // One blow in the head takes it off; a bullet of the pistol does not.
    for (const WeaponKind kind : {WeaponKind::Axe, WeaponKind::Pistol}) {
        Mission mission(meylan());
        while (mission.hackers().empty()) mission.update(1.0f / 30);
        const Vec3 from = mission.hackers()[0].body.feet() + Vec3{0, 1.65f, 1};
        CHECK(mission.shoot(from, {0, 0, -1}, 2.2f, Arsenal::spec(kind).damage));
        CHECK(!mission.hackers()[0].alive() && mission.hackers()[0].headless == (kind == WeaponKind::Axe));
    }
}

void lolo_takes_the_axe() {
    Mission mission(meylan());
    CHECK(!mission.lolo().has_axe());
    int strongest = 0;
    std::map<int, int> before;
    for (int i = 0; i < 30 * 200 && mission.state() == Mission::State::Playing; ++i) {
        mission.update(1.0f / 30);
        for (const Hacker& hacker : mission.hackers()) {
            if (before.contains(hacker.number)) strongest = std::max(strongest, before[hacker.number] - hacker.health);
            before[hacker.number] = hacker.health;
        }
    }
    CHECK(mission.lolo().has_axe() && strongest == 35);
    CHECK(mission.state() == Mission::State::Lost);  // still needs the player
    mission.restart();
    CHECK(!mission.lolo().has_axe());

    Level without = meylan();
    without.lolo_axe.reset();
    Mission bare(without);
    for (int i = 0; i < 900; ++i) bare.update(1.0f / 30);
    CHECK(!bare.lolo().has_axe());
}

void axes_have_a_shape() {
    const AxeModel red(AxeModel::Owner::Player), blue(AxeModel::Owner::Lolo);
    CHECK(red.parts().size() == 1 && std::string(red.parts()[0].mesh) != blue.parts()[0].mesh);
    // Leaning, it stands on the floor and does not go through the wall.
    const AxePlace& place = *meylan().axe;
    const AxeModel waiting = AxeModel::leaning(AxeModel::Owner::Player, place);
    const Mat4& m = waiting.parts()[0].placement;
    float lowest = 9, nearest = 99;
    // The two ends of the handle, the edge of the blade and the point behind it.
    for (const Vec3 p : {Vec3{-0.015f, -0.17f, 0.02f}, Vec3{0.015f, -0.17f, -0.02f}, Vec3{0, 0.49f, 0}, Vec3{0.015f, 0.42f, -0.103f}, Vec3{-0.015f, 0.42f, 0.101f}}) {
        lowest = std::min(lowest, m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13] - place.base.y);
        nearest = std::min(nearest, m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12]);
    }
    CHECK(lowest > -0.01f && lowest < 0.05f);
    std::printf("The axe is %.3f m from its wall\n", nearest - 10.1875f);
    CHECK(nearest > 10.1875f);  // the wall
}

// Shoots the first hacker who comes in, from close by; follow: what looks at the game after each step.
template <typename Follow>
void fight(Game& game, WeaponKind kind, float seconds, Follow follow) {
    bool down = false;
    for (float t = 0; t < seconds; t += 1.0f / 30) {
        Controls controls;
        controls.take = kind;
        const Camera eyes = game.camera();
        for (const Hacker& hacker : game.mission()->hackers()) {
            const Vec3 way = hacker.body.feet() + Vec3{0, 1.6f * hacker.spec().size, 0} - eyes.position;
            if (!hacker.alive() || dot(way, way) > 25) continue;
            controls.turn = std::remainder(std::atan2(way.x, -way.z) - eyes.yaw, 6.2832f);
            controls.look_up = std::atan2(way.y, std::hypot(way.x, way.z)) - eyes.pitch;
            controls.shoot = down = !down;
            break;
        }
        game.update(controls, 1.0f / 30);
        follow();
    }
}

// True when some went on the walls: they are not close to every fight.
bool blood_goes_everywhere(Vec3 place) {
    Game game = at(place);
    Blood blood;
    Debris debris;
    SoundDirector sounds;
    std::map<std::string, int> heard;
    bool drops = false;
    fight(game, WeaponKind::Shotgun, 30, [&] {
        blood.follow(game, 1.0f / 30);
        debris.follow(game, 1.0f / 30);
        for (const SoundCue& cue : sounds.listen(game, 1.0f / 30, false)) ++heard[cue.name];
        for (const Debris::Piece& piece : debris.pieces()) drops = drops || piece.look == Debris::Look::Drop;
        CHECK(blood.stains().size() <= 170 && debris.pieces().size() <= 1300);
    });
    const auto count = [&](auto what) { return std::count_if(blood.stains().begin(), blood.stains().end(), what); };
    CHECK(drops && count([](const Blood::Stain& s) { return s.pool; }) > 0);
    const bool walls = count([](const Blood::Stain& s) { return s.out.y == 0; }) > 2;
    CHECK(count([](const Blood::Stain& s) { return s.out.y > 0; }) > 5);
    for (const Blood::Stain& stain : blood.stains()) {
        CHECK(std::abs(dot(stain.out, stain.out) - 1) < 0.01f && stain.size > 0 && stain.size < 1.1f);
        CHECK(stain.shown() <= stain.size + 0.001f && (stain.out.y == 0 || stain.run() == 0));
    }
    CHECK(heard["gore"] > 0 && heard["scream_death"] + heard["scream_hurt"] <= heard["hit"] + heard["down"] + 9);
    Controls again;
    again.restart = true;
    game.update(again, 0);
    blood.follow(game, 0);
    CHECK(blood.stains().empty());
    return walls;
}

void they_scream() {
    Game game = at(where_they_pass().front());
    SoundDirector sounds;
    std::map<std::string, int> heard;
    fight(game, WeaponKind::Pistol, 40, [&] {
        for (const SoundCue& cue : sounds.listen(game, 1.0f / 30, true)) {  // even while somebody talks
            ++heard[cue.name];
            if (cue.name.starts_with("scream")) CHECK(cue.volume > 0.3f && !cue.voice());
        }
    });
    CHECK(heard["scream_hurt"] + heard["scream_death"] > 0 && heard["gore"] > 0);
    CHECK(game.health().wounds() == 0 || heard["scream_player"] > 0);
}

}  // namespace

void gore_tests() {
    axe_must_be_found();
    axe_strikes_without_shooting();
    axe_kills();
    lolo_takes_the_axe();
    axes_have_a_shape();
    const std::vector<Vec3> places = where_they_pass();
    CHECK(std::count_if(places.begin(), places.end(), blood_goes_everywhere) > 0);
    they_scream();
}
