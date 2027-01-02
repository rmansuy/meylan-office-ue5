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
    until(game, 30, [&] { return lolo.down(); }, [&](int i) {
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

void it_is_in_the_menu() {
    Settings settings;
    settings.mode = Mode::Hunt;
    Menu menu(settings);
    menu.open(Menu::Page::Multiplayer);
    CHECK(menu.lines()[1].value == "LOLO AGAINST THE HACKERS" && !menu.lines()[2].locked);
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
    it_is_in_the_menu();
}
