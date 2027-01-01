// Everyone against everyone: the score, the weapons to find, coming back, and the shots between two computers.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <set>

#include "game/daylight.h"
#include "game/guest.h"
#include "game/host.h"
#include "game/music_director.h"
#include "game/sound_director.h"
#include "looks/machine_gun_model.h"
#include "looks/pickup_model.h"
#include "looks/shotgun_model.h"
#include "support.h"
#include "tests.h"

namespace {

float far(Vec3 a, Vec3 b) { return std::sqrt(dot(a - b, a - b)); }

// A large room, with nothing to hide behind.
Level hall() {
    Level level;
    level.boxes = {{{-20, -1, -20}, {20, 0, 20}, {}}, {{-20, 4, -20}, {20, 5, 20}, {}}, {{-21, 0, -20}, {-20, 4, 20}, {}},
                   {{20, 0, -20}, {21, 4, 20}, {}}, {{-20, 0, -21}, {20, 4, -20}, {}}, {{-20, 0, 20}, {20, 4, 21}, {}}};
    level.player_start = {0, 0.02f, 0};
    return level;
}

// What turns the eyes of a player to this place.
Controls aim(const Player& player, Vec3 place) {
    const Camera eyes = player.camera();
    const Vec3 way = place - eyes.position;
    Controls controls;
    controls.turn = std::remainder(std::atan2(way.x, -way.z) - eyes.yaw, 6.2831853f);
    controls.look_up = std::atan2(way.y, std::hypot(way.x, way.z)) - eyes.pitch;
    return controls;
}

void the_best_one_wins() {
    Deathmatch match;
    match.join(0);
    CHECK(match.waiting());
    match.update(10);
    CHECK(match.left() == Deathmatch::kLasts);  // alone, the time waits
    match.join(1);
    match.join(2);
    CHECK(!match.waiting() && match.is_protected(1) && match.winner() == Deathmatch::kNobody);
    match.fall(1, 0, WeaponKind::Pistol);
    match.fall(1, 2, WeaponKind::Pistol);  // already on the floor
    CHECK(match.score(0).kills == 1 && match.score(1).falls == 1 && match.score(2).kills == 0);
    CHECK(match.winner() == 0 && match.news().size() == 1 && match.before_back(1) == Deathmatch::kBeforeBack);
    match.update(Deathmatch::kBeforeBack - 0.1f);
    CHECK(!match.must_come_back(1) && !match.is_protected(2));
    match.update(0.2f);
    CHECK(match.must_come_back(1));
    match.come_back(1);
    CHECK(!match.must_come_back(1) && match.is_protected(1));
    match.attack(1);
    CHECK(!match.is_protected(1));
    match.fall(2, 2, WeaponKind::Count);  // their own grenade
    CHECK(match.score(2).kills == 0 && match.score(2).falls == 1 && match.news().back().killer == Deathmatch::kNobody);
    match.fall(0, 1, WeaponKind::Axe);
    CHECK(match.winner() == Deathmatch::kNobody);  // one for each
    match.leave(0);
    CHECK(match.ranking() == std::vector<int>({1, 2}) && match.winner() == 1);
    match.update(Deathmatch::kLasts);
    CHECK(match.over() && !match.may_start_again());
    match.fall(1, 2, WeaponKind::Pistol);
    CHECK(match.score(2).kills == 0);  // too late
    match.update(Deathmatch::kShowsScores);
    CHECK(match.may_start_again());
}

void weapons_are_found() {
    Arsenal arsenal = Arsenal::only_pistol();
    CHECK(arsenal.has(WeaponKind::Pistol) && !arsenal.has(WeaponKind::Shotgun) && !arsenal.needs_ammo());
    for (int next : {1, -1}) {
        arsenal.update({.next = next}, kStep);
        for (int i = 0; i < 60; ++i) arsenal.update({.take = WeaponKind::MachineGun}, kStep);
        CHECK(arsenal.kind() == WeaponKind::Pistol);
    }
    arsenal.find(WeaponKind::MachineGun);
    for (int i = 0; i < 60; ++i) arsenal.update({}, kStep);
    CHECK(arsenal.kind() == WeaponKind::MachineGun && arsenal.rounds() == 100 && arsenal.spare() == 100 && arsenal.needs_ammo());
    arsenal.find(WeaponKind::MachineGun);
    CHECK(arsenal.spare() == 200);
    arsenal.find_ammo();
    CHECK(arsenal.spare() == 300 && !arsenal.needs_ammo());
    arsenal.update({.next = 1}, kStep);  // over the axe and the shotgun
    for (int i = 0; i < 60; ++i) arsenal.update({}, kStep);
    CHECK(arsenal.kind() == WeaponKind::Pistol);
}

void things_come_back_with_time() {
    Pickups items({{PickupKind::Shotgun, {}}, {PickupKind::MachineGun, {}}}, Pickups::Clock::Seconds);
    items.update(100, kStep);
    items.take(0);
    items.take(1);
    items.update(100 + Pickups::seconds_away(PickupKind::Shotgun), kStep);
    CHECK(items.there(0) && !items.there(1));
    items.update(100 + Pickups::seconds_away(PickupKind::MachineGun), kStep);
    CHECK(items.there(1));
}

void a_duel() {
    Game game(hall(), 3, Mode::Deathmatch);
    CHECK(game.match() && !game.mission() && !game.won() && !game.lost() && !game.over());
    game.join();
    SoundDirector sounds;
    MusicDirector music;
    sounds.listen(game, kStep, false);
    CHECK(far(game.players()[0].feet(), game.players()[1].feet()) > 10);
    CHECK(game.players()[0].grenades().left() == 0 && !game.arsenal().has(WeaponKind::Shotgun));

    const auto attack = [&](bool shoot) {
        Controls controls = aim(game.players()[0], game.players()[1].feet() + Vec3{0, 1, 0});
        controls.shoot = shoot;
        game.play(std::vector<Controls>{controls, {}}, kStep);
    };
    attack(false);
    CHECK(game.rival_in_sight() == 1u);
    attack(true);
    CHECK(game.players()[1].health().left() == 100);  // just arrived
    play(game, {}, Deathmatch::kProtected);
    attack(true);
    CHECK(game.players()[1].health().left() == 100 - Deathmatch::damage(50) && game.health().left() == 100);
    sounds.listen(game, kStep, false);
    std::set<std::string> heard;
    int shots = 1;
    for (; !game.players()[1].down() && shots < 300; ++shots) {
        attack(shots % 30 == 0);
        for (const SoundCue& cue : sounds.listen(game, kStep, false)) heard.insert(cue.name);
        music.follow(game, kStep);
    }
    CHECK(game.match()->score(0).kills == 1 && game.match()->score(1).falls == 1 && game.match()->news().back().weapon == WeaponKind::Pistol);
    CHECK(heard.contains("hit") && heard.contains("scream_death") && music.mood() == MusicDirector::Mood::Fight);
    CHECK(!game.over() && !game.rival_in_sight());

    play(game, {}, Deathmatch::kBeforeBack + 0.1f);
    const Player& back = game.players()[1];
    CHECK(!back.down() && back.health().left() == 100 && far(back.feet(), game.feet()) > 10 && game.match()->is_protected(1));

    // The axe, from close.
    Game close(hall(), 3, Mode::Deathmatch);
    close.join();
    for (int i = 0; i < 60 * 20 && far(close.players()[0].feet(), close.players()[1].feet()) > 1.5f; ++i) {
        Controls walk = aim(close.players()[0], close.players()[1].feet() + Vec3{0, 1, 0});
        walk.advance = 1;
        close.play(std::vector<Controls>{walk, {}}, kStep);
    }
    CHECK(far(close.players()[0].feet(), close.players()[1].feet()) <= 1.5f);
}

void it_ends_and_starts_again() {
    Game game(hall(), 1, Mode::Deathmatch);
    game.join();
    Daylight day;
    day.follow(game, kStep);
    CHECK(day.night() == 0);
    for (int i = 0; i < 30 * 601; ++i) game.update({}, 1.0f / 30), day.follow(game, 1.0f / 30);
    CHECK(game.over() && !game.won() && !game.lost() && !game.may_start_again() && day.night() > 0.7f);
    const Vec3 before = game.feet();
    Controls run;
    run.advance = 1;
    run.shoot = true;
    play(game, run, 1);
    CHECK(far(before, game.feet()) < 0.01f && game.shots() == 0);  // they only look
    play(game, {}, Deathmatch::kShowsScores);
    CHECK(game.may_start_again());
    Controls again;
    again.restart = true;
    game.update(again, kStep);
    CHECK(!game.over() && game.match()->left() == Deathmatch::kLasts && game.players().size() == 2);
}

// In the real building: nobody comes back in a wall, and the weapons are there only for this game.
void the_building_is_ready() {
    Game game(meylan(), 5, Mode::Deathmatch);
    for (int i = 1; i < 8; ++i) game.join();
    for (std::size_t i = 0; i < 8; ++i)
        for (std::size_t other = 0; other < i; ++other) CHECK(far(game.players()[i].feet(), game.players()[other].feet()) > 4);
    for (const Player& player : game.players()) CHECK(Player::fits(player.feet(), game.solids()));
    play(game, {}, 1);
    for (const Player& player : game.players()) CHECK(player.on_ground() && player.feet().y > -1);
    std::set<PickupKind> kinds;
    for (const PickupPlace& item : game.pickups().places()) {
        kinds.insert(item.kind);
        if (item.kind != PickupKind::Shotgun && item.kind != PickupKind::MachineGun) continue;
        for (const Box& wall : game.solids()) CHECK(!wall.overlaps(item.base + Vec3{-0.2f, 0.05f, -0.2f}, item.base + Vec3{0.2f, 0.3f, 0.2f}));
    }
    CHECK(kinds.size() == static_cast<std::size_t>(PickupKind::Count) && game.axe_waits());
    const Game mission(meylan());
    for (const PickupPlace& item : mission.pickups().places()) CHECK(item.kind < PickupKind::Shotgun);

    // Somebody walks over a shotgun.
    Level level = hall();
    for (int x = -18; x <= 18; x += 2)
        for (int z = -18; z <= 18; z += 2) level.weapons.push_back({PickupKind::Shotgun, {static_cast<float>(x), 0, static_cast<float>(z)}});
    Game armed(level, 1, Mode::Deathmatch);
    Controls walk;
    walk.advance = 1;
    play(armed, walk, 1);
    CHECK(armed.arsenal().has(WeaponKind::Shotgun) && armed.arsenal().kind() == WeaponKind::Shotgun && armed.just_taken() == PickupKind::Shotgun);
    // When the second player comes, the first one has no more than them; the third one changes nothing.
    CHECK(armed.join() == 1 && !armed.arsenal().has(WeaponKind::Shotgun) && armed.pickups().taken() == 0 && !armed.match()->waiting());
    play(armed, walk, 1);
    CHECK(armed.arsenal().has(WeaponKind::Shotgun) && armed.join() == 2 && armed.arsenal().has(WeaponKind::Shotgun) && armed.match()->left() < Deathmatch::kLasts);
}

// The guest shoots at someone who runs, as they see them: 100 ms late.
void a_late_shot_still_hits() {
    Game there(hall(), 2, Mode::Deathmatch), here(hall());
    Host host(there);
    Guest guest(here);
    const int number = host.join();
    std::deque<std::pair<int, Archive::Bytes>> to_host, to_guest;
    constexpr int kFrames = 6;
    int shots = 0, now = 0;
    const auto frame = [&](Controls theirs, Controls mine) {
        ++now;
        for (; !to_host.empty() && to_host.front().first <= now; to_host.pop_front()) host.hear(number, to_host.front().second);
        host.play(theirs, kStep);
        if (const auto found = host.packets().find(number); found != host.packets().end()) to_guest.push_back({now + kFrames, found->second});
        for (; !to_guest.empty() && to_guest.front().first <= now; to_guest.pop_front()) guest.hear(to_guest.front().second);
        guest.play(mine, kStep);
        to_host.push_back({now + kFrames, guest.packet()});
    };
    for (int i = 0; i < 180; ++i) frame({}, {});
    CHECK(here.mode() == Mode::Deathmatch && here.match() && !here.mission() && here.players().size() == 2 && here.match()->left() < Deathmatch::kLasts);
    int hits = 0;
    for (int i = 0; i < 60 * 40; ++i) {
        Controls run;
        run.run = true;
        run.strafe = i / 90 % 2 == 0 ? 1.0f : -1.0f;
        const float left = there.players()[0].health().left();
        Controls mine = here.me().down() ? Controls{} : aim(here.me(), here.players()[0].feet() + Vec3{0, 1, 0});
        mine.shoot = i % 30 == 0 && !here.players()[0].down() && !here.match()->is_protected(0) && here.arsenal().rounds() > 0;
        mine.reload = here.arsenal().rounds() == 0;
        if (mine.shoot && !here.arsenal().reloading()) ++shots;
        frame(run, mine);
        if (there.players()[0].health().left() < left) ++hits;
    }
    std::printf("Late shots: %d of %d hit someone who runs\n", hits, shots);
    CHECK(shots > 20 && hits >= shots * 8 / 10);
    for (int i = 0; i < 30; ++i) frame({}, {});
    CHECK(here.match()->score(number).kills == there.match()->score(number).kills && there.match()->score(number).kills > 3);
    CHECK(here.match()->score(0).falls == there.match()->score(0).falls);
}

// A weapon on the ground is made of all the parts of the one in the hands.
void weapons_are_seen() {
    const ShotgunModel shotgun(0);
    const MachineGunModel machine_gun(0);
    const Pickups items({{PickupKind::Shotgun, {}}, {PickupKind::MachineGun, {}}}, Pickups::Clock::Seconds);
    const PickupModel seen(items);
    CHECK(seen.parts().size() == shotgun.parts().size() + machine_gun.parts().size());
    for (std::size_t i = 0; i < seen.parts().size(); ++i)
        CHECK(seen.parts()[i].mesh == (i < shotgun.parts().size() ? shotgun.parts()[i] : machine_gun.parts()[i - shotgun.parts().size()]).mesh);
}

}  // namespace

void deathmatch_tests() {
    the_best_one_wins();
    weapons_are_found();
    things_come_back_with_time();
    a_duel();
    it_ends_and_starts_again();
    the_building_is_ready();
    weapons_are_seen();
    a_late_shot_still_hits();
}
