// One player is Lolo, against the hackers: the roles, the fight, the way to the truck, and breaking free.

#include <algorithm>
#include <cmath>
#include <functional>

#include "game/guest.h"
#include "game/host.h"
#include "game/menu.h"
#include "game/sound_director.h"
#include "support.h"
#include "tests.h"

namespace {

float far(Vec3 a, Vec3 b) { return std::sqrt(dot(a - b, a - b)); }

// A large room, with Lolo at one end and the truck at the other.
Level hall() {
    Level level;
    level.boxes = {{{-20, -1, -20}, {20, 0, 20}, {}}, {{-20, 4, -20}, {20, 5, 20}, {}}, {{-21, 0, -20}, {-20, 4, 20}, {}},
                   {{20, 0, -20}, {21, 4, 20}, {}}, {{-20, 0, -21}, {20, 4, -20}, {}}, {{-20, 0, 20}, {20, 4, 21}, {}}};
    level.player_start = {0, 0.02f, 0};
    level.lolo = Vec3{0, 0, -12};
    level.lolo_yaw = 3.1415927f;  // to the south
    level.truck_path = {{-15, 0, 14}, {12, 0, 14}};
    return level;
}

Controls aim(const Player& player, Vec3 place) {
    const Camera eyes = player.camera();
    const Vec3 way = place - eyes.position;
    Controls controls;
    controls.turn = std::remainder(std::atan2(way.x, -way.z) - eyes.yaw, 6.2831853f);
    controls.look_up = std::atan2(way.y, std::hypot(way.x, way.z)) - eyes.pitch;
    controls.reload = player.arsenal().rounds() == 0;
    return controls;
}

// Plays until something happens; false when it never does.
bool until(Game& game, float seconds, const std::function<bool()>& done, const std::function<std::vector<Controls>(int)>& what) {
    for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) {
        if (done()) return true;
        game.play(what(i), kStep);
    }
    return done();
}

std::vector<Controls> nothing(int) { return {}; }

// The player 1 shoots at Lolo, comes close, and lifts them.
std::vector<Controls> attack(const Game& game, int step) {
    const Player &lolo = game.players()[0], &hacker = game.players()[1];
    Controls controls = aim(hacker, lolo.feet() + Vec3{0, lolo.down() ? 0.2f : 1.0f, 0});
    const bool close = far(hacker.feet(), lolo.feet()) < 1;
    controls.advance = close ? 0 : 1;
    controls.shoot = !lolo.down() && step % 2 == 0;
    return {{}, controls};
}

void rounds_and_roles() {
    Hunt hunt;
    CHECK(hunt.lolo() == Hunt::kNobody && hunt.ranking().empty());
    for (int i : {0, 1, 2}) hunt.join(i);
    CHECK(hunt.is_lolo(0) && hunt.enemies(0, 2) && hunt.enemies(1, 0) && !hunt.enemies(1, 2) && !hunt.enemies(0, 0));
    CHECK(hunt.hackers_to_add() == Hunt::kTeam - 2);
    hunt.fall(1);
    hunt.update(Hunt::kBeforeBack - 0.1f);
    CHECK(!hunt.must_come_back(1));
    hunt.update(0.2f);
    CHECK(hunt.must_come_back(1));
    hunt.come_back(1);
    CHECK(hunt.is_protected(1) && !hunt.is_protected(2));
    hunt.update(Hunt::kLasts);
    CHECK(hunt.ending() == Hunt::End::Held && hunt.held(0) == Hunt::kLasts && hunt.held(1) == Hunt::kNever && !hunt.may_start_again());
    hunt.update(Hunt::kShowsEnd);
    CHECK(hunt.may_start_again());
    hunt.leave(1);
    hunt.next_round();
    CHECK(hunt.is_lolo(2) && !hunt.over() && hunt.left() == Hunt::kLasts && hunt.held(0) == Hunt::kLasts);
    hunt.next_round();
    CHECK(hunt.is_lolo(0) && hunt.ranking() == std::vector<int>({0, 2}));
    hunt.leave(0);
    hunt.leave(2);
    hunt.next_round();
    CHECK(hunt.lolo() == Hunt::kNobody);
    hunt.join(1);
    CHECK(hunt.is_lolo(1));
}

float seconds_to_break_free(Hunt& hunt, float between, bool carried) {
    hunt.fall(0);
    for (int i = 1; i < 6000; ++i) {
        hunt.struggle(std::fmod(static_cast<float>(i) * kStep, between) < between / 2, carried, kStep);
        if (hunt.freed() < 1) continue;
        hunt.rise();
        return static_cast<float>(i) * kStep;
    }
    return 1000;
}

void breaking_free() {
    Hunt hunt;
    hunt.join(0);
    hunt.join(1);
    const float first = seconds_to_break_free(hunt, 0.16f, true), second = seconds_to_break_free(hunt, 0.16f, true);
    CHECK(first > 5 && first < 12 && second > first * 1.1f);
    CHECK(seconds_to_break_free(hunt, 10000, true) == 1000);  // the trigger held is not enough
    Hunt alone;
    alone.join(0);
    CHECK(seconds_to_break_free(alone, 10000, false) < 25);  // forgotten on the floor
    alone.join(1);
    alone.fall(0);
    alone.update(Hunt::kLasts);
    CHECK(!alone.over());  // a last chance for the hackers
    alone.grab(1, Hunt::kGrabs);
    CHECK(alone.carrier() == 1);
    alone.rise();
    CHECK(alone.carrier() == Hunt::kNobody && alone.is_stunned(1));
    alone.update(kStep);
    CHECK(alone.ending() == Hunt::End::Held);
}

void everybody_has_a_place() {
    Game game(hall(), 3, Mode::Hunt);
    CHECK(game.hunt() && game.mission() && !game.match() && !game.over() && game.hunt()->is_lolo(0));
    game.join();
    game.join();
    const Player &lolo = game.players()[0], &one = game.players()[1];
    CHECK(far(lolo.feet(), *game.level().lolo) < 1 && lolo.arsenal().has(WeaponKind::Axe) && lolo.arsenal().has(WeaponKind::MachineGun) && lolo.arsenal().kind() == WeaponKind::Pistol);
    CHECK(far(one.feet(), game.mission()->truck().way_in()) < 6 && !one.arsenal().has(WeaponKind::Shotgun) && far(one.feet(), game.players()[2].feet()) > 0.8f);
    CHECK(game.mission()->truck().state() == Truck::State::Parked);
    std::size_t most = 0;
    until(game, 8, [&] { most = std::max(most, game.mission()->hackers().size()); return false; }, nothing);
    CHECK(most == 3);  // with the two players, they are five
    game.leave(0);
    CHECK(game.hunt()->is_lolo(1) && far(game.players()[1].feet(), *game.level().lolo) < 1 && game.players()[1].arsenal().has(WeaponKind::Axe));
}

void friends_do_not_hurt_each_other() {
    Level room = hall();
    room.lolo = Vec3{-15, 0, -15};
    Game game(room, 3, Mode::Hunt);
    for (int i = 0; i < 5; ++i) game.join();  // nobody else comes
    until(game, 3, [] { return false; }, nothing);
    CHECK(game.mission()->hackers().empty());
    until(game, 2, [] { return false; }, [&](int i) {
        std::vector<Controls> all(6);
        all[1] = aim(game.players()[1], game.players()[2].feet() + Vec3{0, 1, 0});
        all[1].shoot = i % 2;
        return all;
    });
    CHECK(game.players()[1].shots() > 3 && game.players()[2].health().wounds() == 0);
    // A bullet goes through a friend, and hurts Lolo three times less than another player.
    Hunt hunt;
    CHECK(Hunt::damage_to_lolo(33) == 11 && Hunt::damage_to_lolo(1) == 1);
    until(game, 4, [&] { return game.players()[0].health().wounds() > 0; }, [&](int i) {
        std::vector<Controls> all(6);
        all[1] = aim(game.players()[1], game.players()[0].feet() + Vec3{0, 1, 0});
        all[1].shoot = i % 2;
        return all;
    });
    CHECK(game.players()[0].health().left() > 85 && game.players()[0].health().left() < 100);
}

void a_player_takes_lolo_away() {
    Game game(hall(), 3, Mode::Hunt);
    for (int i = 0; i < 5; ++i) game.join();
    SoundDirector sounds;
    sounds.listen(game, kStep, false);
    const Player &lolo = game.players()[0], &hacker = game.players()[1];
    CHECK(until(game, 60, [&] { return lolo.down(); }, [&](int i) { return attack(game, i); }));
    CHECK(!game.lost() && !game.over());
    CHECK(until(game, 20, [&] { return game.hunt()->carrier() == 1; }, [&](int i) { return attack(game, i); }));
    CHECK(game.lolo_carried());
    bool danger = false;
    for (const SoundCue& cue : sounds.listen(game, kStep, false)) danger = danger || cue.name == "danger";
    CHECK(danger);
    const Vec3 from = hacker.feet();
    const auto to_truck = [&](int) {
        Controls controls = aim(hacker, game.mission()->truck().way_in() + Vec3{0, 1, 0});
        controls.advance = 1;
        controls.run = controls.shoot = true;  // in vain
        return std::vector<Controls>{{}, controls};
    };
    const int shots = hacker.shots();
    until(game, 2, [] { return false; }, to_truck);
    CHECK(far(hacker.feet(), from) > 3 && far(hacker.feet(), from) < 4.5f && hacker.shots() == shots);
    CHECK(far(lolo.feet(), hacker.feet()) < 1.5f && lolo.held());
    CHECK(far(game.mission()->lolo().body().feet(), hacker.feet()) < 0.2f);
    CHECK(until(game, 40, [&] { return game.over(); }, to_truck));
    CHECK(game.hunt()->ending() == Hunt::End::Taken && game.hunt()->held(0) > 0 && game.mission()->state() == Mission::State::Lost);
    CHECK(!game.may_start_again());
    until(game, Hunt::kShowsEnd + 0.1f, [] { return false; }, nothing);
    CHECK(game.may_start_again());
    Controls again;
    again.restart = true;
    game.play({again}, kStep);
    CHECK(game.hunt()->is_lolo(1) && !game.over() && !lolo.down() && !lolo.arsenal().has(WeaponKind::Axe));
}

void lolo_breaks_free() {
    Game game(hall(), 3, Mode::Hunt);
    for (int i = 0; i < 5; ++i) game.join();
    const Player &lolo = game.players()[0], &hacker = game.players()[1];
    CHECK(until(game, 80, [&] { return game.hunt()->carrier() == 1; }, [&](int i) { return attack(game, i); }));
    CHECK(until(game, 20, [&] { return !lolo.down(); }, [&](int i) {
        Controls click;
        click.shoot = i % 10 < 5;
        return std::vector<Controls>{click};
    }));
    CHECK(!game.lolo_carried() && !lolo.held() && lolo.health().left() == Hunt::kRisesWith && game.hunt()->is_protected(0) && game.hunt()->is_stunned(1));
    CHECK(Player::fits(lolo.feet(), game.solids()) && lolo.feet().y < 0.2f);
    // Lolo strikes back.
    CHECK(until(game, 20, [&] { return hacker.down(); }, [&](int i) {
        Controls controls = aim(lolo, hacker.feet() + Vec3{0, 1.2f, 0});
        controls.shoot = i % 2;
        return std::vector<Controls>{controls};
    }));
    CHECK(until(game, Hunt::kBeforeBack + 1, [&] { return !hacker.down(); }, nothing));
    CHECK(far(hacker.feet(), game.mission()->truck().way_in()) < 6);
}

// Nobody plays them, and Lolo does nothing.
void the_others_take_lolo_away() {
    for (const std::uint32_t seed : {1u, 2u}) {
        Game game(meylan(), seed, Mode::Hunt);
        CHECK(until(game, 300, [&] { return game.over(); }, nothing));
        CHECK(game.hunt()->ending() == Hunt::End::Taken);
    }
}

void lolo_fights_them() {
    Game game(hall(), 3, Mode::Hunt);
    const Player& lolo = game.players()[0];
    int down = 0;
    until(game, 30, [&] { return lolo.down(); }, [&](int) {
        for (const Hacker& one : game.mission()->hackers()) {
            if (!one.alive()) { down = std::max(down, one.number + 1); continue; }
            Controls controls = aim(lolo, one.body.feet() + Vec3{0, 1.2f, 0});
            controls.take = WeaponKind::MachineGun;
            controls.shoot = true;
            return std::vector<Controls>{controls};
        }
        return std::vector<Controls>{};
    });
    CHECK(down >= 4 && !lolo.down());
}

void on_two_computers() {
    Game here(hall(), 3, Mode::Hunt), there(hall(), 9);
    Host host(here);
    Guest guest(there);
    const int number = host.join();
    const auto both = [&](const Controls& mine, const Controls& theirs) {
        host.play(mine, kStep);
        for (const auto& [player, packet] : host.packets()) guest.hear(packet);
        guest.play(theirs, kStep);
        host.hear(number, guest.packet());
    };
    for (int i = 0; i < 60; ++i) both({}, {});
    CHECK(there.mode() == Mode::Hunt && there.hunt() && there.hunt()->is_lolo(0) && !there.hunt()->is_lolo(1) && &there.me() == &there.players()[1]);
    for (int i = 0; i < 90 * 60 && !there.lolo_carried() && !there.over(); ++i) both({}, attack(there, i)[1]);
    CHECK(there.lolo_carried() && here.lolo_carried() && there.hunt()->lolo_down());
    for (int i = 0; i < 90 * 60 && !there.over(); ++i) {
        Controls controls = aim(there.players()[1], there.mission()->truck().way_in() + Vec3{0, 1, 0});
        controls.advance = 1;
        both({}, controls);
    }
    for (int i = 0; i < 10; ++i) both({}, {});
    CHECK(there.hunt()->ending() == Hunt::End::Taken && here.hunt()->ending() == Hunt::End::Taken);
    for (int i = 0; i < 360; ++i) both({}, {});
    Controls again;
    again.restart = true;
    both({}, again);
    for (int i = 0; i < 10; ++i) both({}, {});
    CHECK(there.hunt()->is_lolo(1) && here.hunt()->is_lolo(1) && there.me().arsenal().has(WeaponKind::Axe) && !there.over());
}

void roro_has_a_role() {
    Hunt hunt(true);
    hunt.join(0);
    CHECK(hunt.is_lolo(0) && hunt.roro() == Hunt::kNobody && hunt.hackers_to_add() == Hunt::kTeam);
    for (int i : {1, 2, 3}) hunt.join(i);
    CHECK(hunt.is_roro(1) && hunt.with_lolo(0) && hunt.with_lolo(1) && !hunt.with_lolo(2) && hunt.roro_waits());
    CHECK(!hunt.enemies(0, 1) && hunt.enemies(1, 2) && hunt.enemies(3, 0) && !hunt.enemies(2, 3));
    CHECK(hunt.hackers_to_add() == Hunt::kTeam - 2);  // not more of them before Roro is there
    hunt.update(Hunt::kRoroComes - 1);
    CHECK(!hunt.must_come_back(1) && hunt.before_back(1) > 0.9f);
    hunt.update(1.1f);
    CHECK(hunt.must_come_back(1));
    hunt.come_back(1);
    CHECK(!hunt.roro_waits() && hunt.hackers_to_add() == Hunt::kTeam + Hunt::kMore - 2);
    hunt.fall(1);
    CHECK(!hunt.roro_waits() && hunt.before_back(1) == Hunt::kRoroBack);  // first, they see where they fell
    hunt.update(Hunt::kRoroBack / 2);
    CHECK(hunt.roro_waits() && !hunt.must_come_back(1));
    hunt.fall(0);
    hunt.grab(1, 5);
    CHECK(hunt.carrier() == Hunt::kNobody);  // never by a friend
    for (int i = 0; i < 4 * 60; ++i) hunt.help(kStep);
    CHECK(hunt.freed() == 1);
    hunt.next_round();
    CHECK(hunt.is_lolo(1) && hunt.is_roro(2) && hunt.roro_waits() && hunt.before_back(2) == Hunt::kRoroComes);
    hunt.leave(2);
    CHECK(hunt.roro() == Hunt::kNobody && hunt.hackers_to_add() == Hunt::kTeam - 2);
    hunt.update(50);
    hunt.join(2);
    CHECK(hunt.is_roro(2) && std::abs(hunt.before_back(2) - 10) < 0.1f);
}

// They shoot at the closest hacker that nobody plays.
Controls defend(const Game& game, const Player& player) {
    const Hacker* closest = nullptr;
    for (const Hacker& one : game.mission()->hackers())
        if (one.alive() && (!closest || far(one.body.feet(), player.feet()) < far(closest->body.feet(), player.feet()))) closest = &one;
    if (!closest) return {};
    Controls controls = aim(player, closest->body.feet() + Vec3{0, 1.2f, 0});
    if (player.arsenal().has(WeaponKind::MachineGun)) controls.take = WeaponKind::MachineGun;
    controls.shoot = player.arsenal().kind() == WeaponKind::MachineGun || static_cast<int>(game.elapsed() * 10) % 2;
    return controls;
}

// From the helicopter to the help of Lolo, and back after a fall.
void roro_comes() {
    Level level = hall();
    level.boxes.erase(level.boxes.begin() + 1);  // no ceiling
    level.player_drop = 20;
    Game game(level, 3, Mode::Rescue);
    for (int i = 0; i < 3; ++i) game.join();
    const auto lolo_defends = [&](int) { return std::vector<Controls>{defend(game, game.players()[0])}; };
    const Player &lolo = game.players()[0], &roro = game.players()[1], &hacker = game.players()[2];
    SoundDirector sounds;
    sounds.listen(game, kStep, false);
    const Vec3 before = roro.feet();
    CHECK(roro.aloft() && roro.down() && roro.feet().y > 20 && !lolo.aloft() && !hacker.aloft());
    until(game, 5, [] { return false; }, lolo_defends);
    CHECK(far(roro.feet(), before) > 5 && roro.health().wounds() == 0 && roro.shots() == 0);
    CHECK(until(game, Hunt::kRoroComes, [&] { return !roro.down(); }, lolo_defends));
    CHECK(roro.arrival().phase() == Arrival::Phase::Aboard && !roro.aloft() && roro.arsenal().kind() == WeaponKind::Pistol && !roro.arsenal().has(WeaponKind::Shotgun));
    CHECK(until(game, 30, [&] { return !roro.arrival().flying(); }, lolo_defends));
    CHECK(roro.feet().y < 0.1f && roro.health().wounds() == 0);
    // A hacker shoots Roro, who comes back later.
    CHECK(until(game, 120, [&] { return roro.down(); }, [&](int i) {
        std::vector<Controls> all(4);
        all[0] = defend(game, lolo);
        all[2] = aim(hacker, roro.feet() + Vec3{0, 1, 0});
        all[2].shoot = i % 2;
        return all;
    }));
    CHECK(!game.over() && lolo.health().left() > 0);
    const Vec3 fell = roro.feet();
    until(game, 2, [] { return false; }, lolo_defends);
    CHECK(!roro.aloft() && far(roro.feet(), fell) < 1);
    until(game, 4, [] { return false; }, lolo_defends);
    CHECK(roro.aloft());
    CHECK(until(game, Hunt::kRoroBack, [&] { return !roro.down(); }, lolo_defends));
    CHECK(roro.arrival().flying() && roro.health().left() == Health::kFull);
}

void roro_helps_lolo_up() {
    Level level = hall();
    level.player_start = {1, 0.02f, -11};  // next to Lolo
    Game game(level, 3, Mode::Rescue);
    for (int i = 0; i < 7; ++i) game.join();
    const Player &lolo = game.players()[0], &roro = game.players()[1], &hacker = game.players()[2];
    const auto come = [&] {
        Controls controls = defend(game, roro);
        if (far(roro.feet(), lolo.feet()) < 1) return controls;
        controls = aim(roro, lolo.feet() + Vec3{0, 1, 0});
        controls.advance = 1;
        return controls;
    };
    const auto both_defend = [&](int) { return std::vector<Controls>{defend(game, lolo), come()}; };
    CHECK(until(game, Hunt::kRoroComes + 2, [&] { return !roro.down() && far(roro.feet(), lolo.feet()) < 1; }, both_defend));
    CHECK(until(game, 60, [&] { return lolo.down(); }, [&](int i) {
        std::vector<Controls> all(3);
        all[1] = come();
        all[2] = aim(hacker, lolo.feet() + Vec3{0, 1, 0});
        all[2].shoot = i % 2;
        return all;
    }));
    const float fell = game.elapsed();
    CHECK(until(game, 10, [&] { return !lolo.down(); }, both_defend));  // without a click
    CHECK(game.elapsed() - fell < 4 && lolo.health().left() == Hunt::kRisesWith);
}

void roro_on_two_computers() {
    Game here(hall(), 3, Mode::Rescue), there(hall(), 9);
    Host host(here);
    Guest guest(there);
    const int number = host.join();
    for (int i = 0; i < 60 * 62; ++i) {
        host.play(defend(here, here.players()[0]), kStep);
        for (const auto& [player, packet] : host.packets()) guest.hear(packet);
        Controls looks;
        looks.turn = 0.001f;
        guest.play(looks, kStep);
        host.hear(number, guest.packet());
        if (i == 600) CHECK(there.mode() == Mode::Rescue && there.hunt()->is_roro(1) && there.me().aloft() && far(there.feet(), here.players()[1].feet()) < 2);
    }
    CHECK(!there.me().aloft() && !there.me().down() && far(there.feet(), here.players()[1].feet()) < 0.5f);
}

void it_is_in_the_menu() {
    Settings settings;
    settings.mode = Mode::Hunt;
    Menu menu(settings);
    menu.open(Menu::Page::Multiplayer);
    CHECK(menu.lines()[2].value == "LOLO AGAINST THE HACKERS" && !menu.lines()[3].locked);
    settings.mode = Mode::Rescue;
    Menu other(settings);
    other.open(Menu::Page::Multiplayer);
    CHECK(other.lines()[2].value == "LOLO AND RORO");
}

}  // namespace

void hunt_tests() {
    rounds_and_roles();
    breaking_free();
    everybody_has_a_place();
    friends_do_not_hurt_each_other();
    a_player_takes_lolo_away();
    lolo_breaks_free();
    the_others_take_lolo_away();
    lolo_fights_them();
    on_two_computers();
    roro_has_a_role();
    roro_comes();
    roro_helps_lolo_up();
    roro_on_two_computers();
    it_is_in_the_menu();
}
