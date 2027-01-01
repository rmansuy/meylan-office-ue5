// Lolo, the hackers and their truck.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

#include "game/dice.h"
#include "game/nav_grid.h"
#include "game/route.h"
#include "support.h"
#include "tests.h"

namespace {

constexpr Damage kBullet{50, 100};

// Shoots all the hackers in the head, from one metre away.
void shoot_everybody(Mission& mission) {
    for (std::size_t i = 0; i < mission.hackers().size(); ++i) {
        const Hacker& hacker = mission.hackers()[i];
        if (hacker.alive()) mission.shoot(hacker.body.feet() + Vec3{0, 1.65f, 1}, {0, 0, -1}, 2, kBullet);
    }
}

void lolo_alone_is_kidnapped() {
    Mission mission(meylan());
    float seconds = 0;
    while (!mission.kidnapper() && seconds < 120) {
        mission.update(1.0f / 30);
        seconds += 1.0f / 30;
    }
    CHECK(mission.kidnapper() != nullptr);
    CHECK(seconds > 10);  // the player has time to get ready
    CHECK(mission.state() == Mission::State::Playing);
    const float caught = seconds;
    while (mission.state() == Mission::State::Playing && seconds < 240) {
        mission.update(1.0f / 30);
        seconds += 1.0f / 30;
    }
    CHECK(mission.state() == Mission::State::Lost);
    const Vec3 to_truck = mission.lolo().body().feet() - mission.truck().way_in();
    CHECK(std::sqrt(dot(to_truck, to_truck)) < 0.5f);  // down the stairs and out of the building
    CHECK(mission.truck().state() == Truck::State::Leaving);
    CHECK(mission.lolo().punches() > 0);
    for (int i = 0; i < 900; ++i) mission.update(1.0f / 30);
    CHECK(mission.truck().state() == Truck::State::Away);
    std::printf("Lolo alone: caught after %.0f s, taken away after %.0f s\n", static_cast<double>(caught),
                static_cast<double>(seconds));

    mission.restart();
    CHECK(mission.state() == Mission::State::Playing);
    CHECK(mission.hackers().empty() && mission.wave() == 0);
}

void lolo_is_set_free_and_goes_home() {
    Mission mission(meylan());
    const Vec3 home = mission.lolo().body().feet();
    for (int i = 0; i < 3600 && !mission.kidnapper(); ++i) mission.update(1.0f / 30);
    for (int i = 0; i < 240; ++i) mission.update(1.0f / 30);  // 8 s on the way out
    const Vec3 far = mission.lolo().body().feet() - home;
    CHECK(mission.kidnapper() != nullptr);
    CHECK(std::sqrt(dot(far, far)) > 4);

    for (int i = 0; i < 900; ++i) {
        shoot_everybody(mission);
        CHECK(mission.kidnapper() == nullptr);
        mission.update(1.0f / 30);
    }
    const Vec3 left = mission.lolo().body().feet() - home;
    CHECK(std::sqrt(dot(left, left)) < 0.3f);
}

void lolo_is_saved_after_all_the_waves() {
    Mission mission(meylan());
    int shown = 0;
    int trucks = 0;
    Truck::State before = Truck::State::Away;
    for (int i = 0; i < 9000 && mission.state() == Mission::State::Playing; ++i) {
        mission.update(1.0f / 30);
        shoot_everybody(mission);
        shown = std::max(shown, mission.wave());
        trucks += mission.truck().state() == Truck::State::Arriving && before != Truck::State::Arriving;
        before = mission.truck().state();
    }
    CHECK(shown == Mission::waves() && trucks == shown);  // one for each wave
    CHECK(mission.state() == Mission::State::Won);
    for (int i = 0; i < 900; ++i) mission.update(1.0f / 30);
    CHECK(mission.truck().state() == Truck::State::Parked);  // nobody drives the last one away
}

// Some come by the emergency exit, the others by the entrance.
void hackers_take_both_doors() {
    const Level level = meylan();
    CHECK(level.back_door.has_value());
    int by_the_back = 0, by_the_front = 0;
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Mission mission(level, seed);
        std::set<int> back, front;
        for (int i = 0; i < 1800 && mission.state() == Mission::State::Playing; ++i) {
            mission.update(1.0f / 30);
            for (const Hacker& hacker : mission.hackers()) {
                const Vec3 at = hacker.body.feet();
                if (at.y < -0.1f || at.y > 3 || hacker.carries_lolo) continue;  // on one of the two stairs
                if (at.x < -10 && at.z > -1.3f && at.z < 1.1f) back.insert(hacker.number);
                if (at.x > 3.2f && at.x < 10 && at.z < 1.6f) front.insert(hacker.number);
            }
        }
        by_the_back += static_cast<int>(back.size());
        by_the_front += static_cast<int>(front.size());
    }
    std::printf("Hackers: %d by the emergency exit, %d by the entrance\n", by_the_back, by_the_front);
    CHECK(by_the_back >= 2 && by_the_front >= by_the_back);
}

void hackers_are_hit() {
    Mission mission(meylan());
    while (mission.hackers().empty()) mission.update(1.0f / 30);
    const Vec3 feet = mission.hackers()[0].body.feet();
    const Vec3 at_body = feet + Vec3{0, 1, 1};
    CHECK(!mission.shoot(at_body, {0, 0, -1}, 0.5f, kBullet));  // a wall in between
    CHECK(!mission.shoot(at_body, {0, 0, 1}, 9, kBullet));      // the other way
    CHECK(mission.shoot(at_body, {0, 0, -1}, 9, kBullet).has_value());
    CHECK(mission.hackers()[0].alive());
    mission.shoot(at_body, {0, 0, -1}, 9, kBullet);
    CHECK(!mission.hackers()[0].alive());
    CHECK(!mission.shoot(at_body, {0, 0, -1}, 9, kBullet));  // already down
}

// Each wave brings new kinds of hackers, and the boss comes last.
void hackers_are_different() {
    Mission mission(meylan());
    std::map<int, std::vector<HackerKind>> waves;
    std::map<int, int> armed;
    int seen = 0;
    for (int i = 0; i < 9000 && mission.state() == Mission::State::Playing; ++i) {
        mission.update(1.0f / 30);
        for (const Hacker& hacker : mission.hackers())
            if (hacker.number == seen) {
                CHECK(hacker.health == hacker.spec().health);
                waves[mission.wave()].push_back(hacker.kind);
                armed[mission.wave()] += hacker.armed;
                ++seen;
            }
        CHECK((mission.boss() != nullptr) == std::any_of(mission.hackers().begin(), mission.hackers().end(), [](const Hacker& h) { return h.kind == HackerKind::Boss && h.alive(); }));
        shoot_everybody(mission);
    }
    const auto count = [&](int wave, HackerKind kind) { return std::count(waves[wave].begin(), waves[wave].end(), kind); };
    CHECK(waves[1].size() == 3 && waves[2].size() == 5 && waves[3].size() == 7 && waves[4].size() == 9);
    CHECK(armed[1] == 2 && armed[2] == 3 && armed[3] == 4 && armed[4] == 5);
    CHECK(count(1, HackerKind::Regular) == 3);
    CHECK(count(2, HackerKind::Runner) > 0 && count(2, HackerKind::Brute) == 0);
    CHECK(count(3, HackerKind::Brute) > 0 && count(3, HackerKind::Boss) == 0);
    CHECK(count(4, HackerKind::Boss) == 1 && waves[4].back() == HackerKind::Boss);

    const auto& of = HackerSpec::of;
    CHECK(of(HackerKind::Runner).speed > 1 && of(HackerKind::Runner).health < 100);
    CHECK(of(HackerKind::Brute).speed < 1 && of(HackerKind::Brute).health > 200 && of(HackerKind::Boss).health > 1000);
}

// The boss drops Lolo before being down, and does not take them again at once.
void boss_lets_go() {
    Mission mission(meylan());
    for (int i = 0; i < 15000 && mission.state() == Mission::State::Playing; ++i) {
        mission.update(1.0f / 30);
        const Hacker* boss = mission.boss();
        if (boss && boss->carries_lolo) break;
        for (const Hacker& hacker : mission.hackers())
            if (hacker.kind != HackerKind::Boss && hacker.alive()) mission.shoot(hacker.body.feet() + Vec3{0, 1, 1}, {0, 0, -1}, 2, {999, 999});
    }
    const Hacker* boss = mission.boss();
    CHECK(boss && boss == mission.kidnapper());
    if (!boss) return;
    const auto hit = [&](float height) { return mission.shoot(boss->body.feet() + Vec3{0, height, 1}, {0, 0, -1}, 2, kBullet); };
    const int health = boss->health;  // Lolo has punched a little
    CHECK(!hit(2.3f) && hit(1.9f));  // taller than the others
    CHECK(boss->health == health - 100 && mission.kidnapper() == boss);
    hit(1);
    hit(1);
    CHECK(mission.kidnapper() == boss);
    hit(1);
    hit(1);
    CHECK(!mission.kidnapper() && boss->alive());
    const Vec3 before = boss->body.feet();
    for (int i = 0; i < 30; ++i) mission.update(1.0f / 30);
    const Vec3 after = mission.boss()->body.feet();
    CHECK(before.x == after.x && before.z == after.z && !mission.kidnapper());
}

// The truck follows its path, parks in the last place, and nobody can stand in it.
void truck_comes_and_goes() {
    Truck truck({{0, 0, 0}, {0, 0, -40}, {30, 0, -40}});
    CHECK(truck.state() == Truck::State::Away && !truck.hit_by_ray({}, {1, 0, 0}));
    truck.come();
    for (int i = 0; i < 1200 && truck.state() == Truck::State::Arriving; ++i) {
        truck.update(kStep);
        const Vec3 at = truck.place();
        CHECK(at.x > -0.1f && at.x < 30.1f && at.z < 0.1f && at.z > -40.1f);
    }
    CHECK(truck.state() == Truck::State::Parked && truck.speed() == 0);
    CHECK(std::abs(truck.place().x - 30) < 0.01f && std::abs(truck.yaw() - 1.5708f) < 0.01f);
    CHECK(truck.way_in().x < truck.parked().min.x);
    const Vec3 out = truck.push_out({30, 0, -40.5f}, 0.3f);
    CHECK(out.x == 30 && out.z < truck.parked().min.z - 0.29f);
    CHECK(truck.push_out({30, 0, -45}, 0.3f).z == -45);
    CHECK(std::abs(truck.hit_by_ray({20, 1, -40}, {1, 0, 0}).value_or(0) - 7) < 0.01f);
    truck.leave();
    for (int i = 0; i < 1200; ++i) truck.update(kStep);
    CHECK(truck.state() == Truck::State::Away);

    bool refused = false;
    try {
        Truck({{0, 0, 0}, {5, 0, 5}});  // not along an axis
    } catch (const std::runtime_error&) {
        refused = true;
    }
    CHECK(refused);
}

// Lolo leaves the desk for a hiding place, and a punch hurts only a little.
void lolo_hides_and_punches() {
    Level level = meylan();
    level.lolo_axe.reset();
    Mission mission(level);
    const Vec3 desk = mission.lolo().body().feet();
    bool hidden = false;
    int weakest = 100;
    while (!mission.kidnapper() && mission.wave() < 2) {
        mission.update(1.0f / 30);
        const Vec3 away = mission.lolo().body().feet() - desk;
        hidden = hidden || (mission.lolo().hidden() && std::sqrt(dot(away, away)) > 3);
        for (const Hacker& hacker : mission.hackers()) weakest = std::min(weakest, hacker.health);
    }
    CHECK(hidden && mission.lolo().punches() > 0);
    CHECK(weakest < 100 && weakest > 40);
}

void dice_are_fair() {
    Dice dice(3), same(3), other(4);
    int low = 0, different = 0;
    std::map<std::size_t, int> sides;
    for (int i = 0; i < 6000; ++i) {
        const float a = dice.between(2, 4);
        CHECK(a >= 2 && a < 4 && a == same.between(2, 4));
        different += a != other.between(2, 4);
        low += a < 3;
        ++sides[dice.below(6)];
        same.below(6);
        other.below(6);
    }
    CHECK(low > 2800 && low < 3200 && different > 5900 && sides.size() == 6);
    for (const auto& [side, times] : sides) CHECK(side < 6 && times > 850 && times < 1150);
    CHECK(!dice.chance(0) && dice.chance(1));
}

void routes_turn_aside() {
    const NavGrid grid({{{-10, -1, -10}, {10, 0, 10}, {}}}, {0, 0, 0});
    const auto place = [&](Vec3 at) { return Place{grid.nearest(at), grid.distances_to(grid.nearest(at))}; };
    const Place goal = place({8, 0, 0});
    const std::vector<Place> corners{place({4, 0, 3}), place({-8, 0, -8})};
    const int here = grid.nearest({0, 0, 0});
    Dice dice;
    Route route;
    CHECK(!route.turns_aside() && &route.way(goal.distances) == &goal.distances);
    route.choose(corners, goal.distances, here, 5, dice);
    CHECK(&route.way(goal.distances) == &corners[0].distances);  // the other one is much too far
    route.choose(corners, goal.distances, here, 0.1f, dice);
    CHECK(!route.turns_aside());
}

// Each seed is another story, that can be told again; so is each new game.
void stories_are_different() {
    const auto story = [](Mission& mission) {
        std::vector<int> steps;
        for (int i = 0; i < 900; ++i) {
            mission.update(1.0f / 30);
            if (i % 30 > 0) continue;
            steps.push_back(mission.lolo().body().point());
            for (const Hacker& hacker : mission.hackers()) steps.push_back(hacker.body.point());
        }
        return steps;
    };
    std::set<std::vector<int>> stories;
    std::set<int> refuges;
    for (std::uint32_t seed = 1; seed <= 6; ++seed) {
        Mission mission(meylan(), seed), again(meylan(), seed);
        const auto told = story(mission);
        CHECK(told == story(again));
        stories.insert(told);
        mission.restart();
        stories.insert(story(mission));
        Mission hiding(meylan(), seed);
        for (int i = 0; i < 900 && !hiding.lolo().hidden(); ++i) hiding.update(1.0f / 30);
        refuges.insert(hiding.lolo().body().point());
    }
    CHECK(stories.size() == 12);
    CHECK(refuges.size() > 2);
}

}  // namespace

void mission_tests() {
    lolo_alone_is_kidnapped();
    lolo_is_set_free_and_goes_home();
    lolo_is_saved_after_all_the_waves();
    hackers_take_both_doors();
    hackers_are_hit();
    hackers_are_different();
    boss_lets_go();
    truck_comes_and_goes();
    lolo_hides_and_punches();
    dice_are_fair();
    routes_turn_aside();
    stories_are_different();
}
