// Several players in the same game.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

#include "game/game.h"
#include "support.h"
#include "tests.h"

namespace {

constexpr float kFrame = 1.0f / 30;

Level on_the_ground() {
    Level level = meylan();
    level.player_drop = 0;
    return level;
}

float between(const Player& one, const Player& other) {
    const Vec3 way = one.feet() - other.feet();
    return std::sqrt(dot(way, way));
}

// Turns to this place, and shoots one time out of two.
Controls shoot_at(const Player& player, Vec3 place, bool shoot) {
    const Camera eyes = player.camera();
    const Vec3 way = place - eyes.position;
    Controls controls;
    controls.turn = std::remainder(std::atan2(way.x, -way.z) - eyes.yaw, 6.2832f);
    controls.look_up = std::atan2(way.y, std::hypot(way.x, way.z)) - eyes.pitch;
    controls.shoot = shoot;
    return controls;
}

void they_start_side_by_side() {
    Game game(on_the_ground());
    CHECK(game.players().size() == 1);
    while (game.players().size() < Game::kMostPlayers) CHECK(game.join() == game.players().size() - 1);
    bool refused = false;
    try {
        game.join();
    } catch (const std::runtime_error&) {
        refused = true;
    }
    CHECK(refused && game.players().size() == Game::kMostPlayers);
    Controls again;
    again.restart = true;
    game.update(again, kFrame);
    CHECK(game.players().size() == Game::kMostPlayers);
    for (int i = 0; i < 30; ++i) game.update({}, kFrame);
    for (const Player& one : game.players()) {
        CHECK(one.on_ground() && std::abs(one.feet().y - game.feet().y) < 0.3f);
        for (const Player& other : game.players()) CHECK(&one == &other || between(one, other) > 0.95f);
    }
}

void each_one_has_their_own_things() {
    Game game(on_the_ground());
    game.join();
    game.join();
    for (int i = 0; i < 20; ++i) game.update({}, kFrame);
    const std::vector<Player> before = game.players();
    std::vector<Controls> all(2);  // nothing for the third one
    all[1].advance = 1;
    all[1].take = WeaponKind::Shotgun;
    game.play(all, kFrame);
    all[1].take.reset();
    for (int i = 0; i < 45; ++i) {
        all[1].shoot = i == 40;
        all[1].grenade = i == 41;
        game.play(all, kFrame);
    }
    CHECK(between(before[0], game.players()[0]) < 0.01f && between(before[2], game.players()[2]) < 0.01f);
    CHECK(between(before[1], game.players()[1]) > 2);
    CHECK(game.players()[1].arsenal().kind() == WeaponKind::Shotgun && game.players()[0].arsenal().kind() == WeaponKind::Pistol);
    CHECK(game.players()[1].shots() == 1 && game.players()[0].shots() == 0);
    CHECK(game.players()[1].grenades().left() == 2 && game.players()[0].grenades().left() == 3);

    // What is shown is about the one who plays on this computer.
    CHECK(game.shots() == 0);
    game.watch(1);
    CHECK(game.shots() == 1 && between(game.me(), game.players()[1]) == 0);
    const Player other = game.players()[0];
    Controls turn;
    turn.turn = 1;
    const float yaw = game.camera().yaw;
    game.update(turn, kFrame);
    CHECK(std::abs(game.camera().yaw - yaw - 1) < 0.001f && game.players()[0].camera().yaw == other.camera().yaw);
    bool refused = false;
    try {
        game.watch(3);
    } catch (const std::runtime_error&) {
        refused = true;
    }
    CHECK(refused);
}

void the_game_goes_on_with_one_of_them() {
    Game game(on_the_ground());
    game.join();
    const_cast<Health&>(game.players()[0].health()).hurt(1000, {});
    game.update({}, kFrame);
    CHECK(game.health().down() && !game.lost());
    Controls walk;
    walk.advance = 1;
    const Player before = game.me(), second = game.players()[1];
    for (int i = 0; i < 30; ++i) game.play({walk, walk}, kFrame);
    CHECK(between(before, game.me()) < 0.01f && between(second, game.players()[1]) > 1);
    const float elapsed = game.elapsed();
    const_cast<Health&>(game.players()[1].health()).hurt(1000, {});
    game.update({}, kFrame);
    CHECK(game.lost() && !game.won() && game.elapsed() <= elapsed + kFrame * 1.01f);
}

void a_grenade_hurts_all_of_them() {
    Game game(on_the_ground());
    game.join();
    Controls toss;
    toss.grenade = true;
    toss.look_up = -1.5f;  // at their feet
    game.play({{}, toss}, kFrame);
    std::size_t blasts = 0;
    for (int i = 0; i < 150; ++i) {
        game.update({}, kFrame);
        blasts += game.blasts().size();
    }
    CHECK(blasts == 1 && game.grenades().thrown() == 0 && game.players()[1].grenades().thrown() == 1);
    CHECK(game.players()[0].health().wounds() > 0 && game.players()[1].health().wounds() > 0);
}

void only_one_takes_the_axe() {
    Level level = on_the_ground();
    level.player_start = level.axe->base + Vec3{0.8f, 0, -0.2f};
    Game game(level);
    while (game.players().size() < 4) game.join();
    CHECK(!game.axe_taken());
    play(game, {}, 1);
    const auto owners = std::count_if(game.players().begin(), game.players().end(), [](const Player& one) { return one.arsenal().has(WeaponKind::Axe); });
    CHECK(game.axe_taken() && owners == 1);
}

// Every hacker fights somebody they see rather than somebody closer behind a wall, and whoever shoots them.
void hackers_choose_whom_they_fight() {
    Mission mission(meylan());
    while (mission.hackers().empty()) mission.update(kFrame);
    const auto first = [&]() -> const Hacker& { return mission.hackers().front(); };
    CHECK(first().against == -1);
    const Vec3 under{0, -2.5f, 0};  // below the ground: close, and never seen
    for (int i = 0; i < 30; ++i) {
        const Vec3 feet = first().body.feet(), ahead{std::sin(first().body.yaw()), 0, -std::cos(first().body.yaw())};
        mission.update(kFrame, {feet + under, feet + ahead * 3});
    }
    CHECK(first().against == 1);
    const int number = first().number;
    const auto place = [&] { return first().body.feet() + Vec3{std::sin(first().body.yaw()), 0, -std::cos(first().body.yaw())} * 3.0f; };
    mission.hurt(number, 1, false, 0);
    mission.update(kFrame, {place() + under, place()});
    CHECK(first().against == 0);
    mission.update(kFrame, {std::nullopt, place()});  // the first one is down
    CHECK(first().against == 1);
    mission.update(kFrame, {std::nullopt, std::nullopt});
    CHECK(first().against == -1);
}

struct Battle {
    std::vector<Vec3> places;
    std::vector<int> wounds;
    int fought = 0;  // how many players were fought at the same time, at most
    int wave = 0;
};

Battle battle(std::size_t players) {
    Level level = on_the_ground();
    level.player_start = {4.8f, 0.05f, -3};
    Game game(level);
    while (game.players().size() < players) game.join();
    Battle result;
    for (int i = 0; i < 30 * 60; ++i) {
        std::vector<Controls> all;
        for (const Player& player : game.players()) {
            const Hacker* target = nullptr;
            float closest = 15;
            for (const Hacker& hacker : game.mission()->hackers()) {
                const Vec3 way = hacker.body.feet() - player.feet();
                if (const float away = std::sqrt(dot(way, way)); hacker.alive() && away < closest) closest = away, target = &hacker;
            }
            all.push_back(target ? shoot_at(player, target->body.feet() + Vec3{0, 1.3f, 0}, i % 8 == 0) : Controls{});
        }
        game.play(all, kFrame);
        std::vector<int> fought;
        for (const Hacker& hacker : game.mission()->hackers())
            if (hacker.alive() && hacker.against >= 0) fought.push_back(hacker.against);
        std::sort(fought.begin(), fought.end());
        result.fought = std::max(result.fought, static_cast<int>(std::unique(fought.begin(), fought.end()) - fought.begin()));
    }
    for (const Player& player : game.players()) {
        result.places.push_back(player.feet());
        result.wounds.push_back(player.health().wounds());
    }
    result.wave = game.mission()->wave();
    return result;
}

void they_fight_together() {
    const Battle one = battle(4), same = battle(4);
    const auto wounded = std::count_if(one.wounds.begin(), one.wounds.end(), [](int wounds) { return wounds > 0; });
    std::printf("Four players: %d fought at the same time, %d wounded, wave %d\n", one.fought, static_cast<int>(wounded), one.wave);
    CHECK(one.fought > 1 && wounded > 1);
    CHECK(one.wounds == same.wounds);  // the same controls give the same game
    for (std::size_t i = 0; i < one.places.size(); ++i) CHECK(one.places[i].x == same.places[i].x && one.places[i].z == same.places[i].z);
}

}  // namespace

void players_tests() {
    they_start_side_by_side();
    each_one_has_their_own_things();
    the_game_goes_on_with_one_of_them();
    a_grenade_hurts_all_of_them();
    only_one_takes_the_axe();
    hackers_choose_whom_they_fight();
    they_fight_together();
}
