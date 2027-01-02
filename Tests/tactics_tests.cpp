// How the hackers fight: cover, shooting back, coming to look for the player, and searching the building.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "game/cover.h"
#include "game/escort.h"
#include "game/game.h"
#include "support.h"
#include "tests.h"

namespace {

using Tactic = Hacker::Tactic;
constexpr float kFrame = 1.0f / 30;
constexpr Vec3 kLanding{-7.5f, 3.27f, -4.5f};

float length(Vec3 v) { return std::sqrt(dot(v, v)); }

bool blocked(const std::vector<Box>& walls, Vec3 from, Vec3 to) {
    const float away = length(to - from);
    return std::any_of(walls.begin(), walls.end(), [&](const Box& wall) {
        const auto hit = wall.hit_by_ray(from, (to - from) * (1 / away));
        return hit && *hit < away;
    });
}

void cover_hides() {
    const Box floor{{-10, -1, -10}, {10, 0, 10}, {}}, wall{{-1, 0, -4}, {-0.8f, 3, -1}, {}}, desk{{-1, 0, 1}, {-0.4f, 1.15f, 3}, {}};
    const Vec3 eyes{6, 1.65f, 0};
    const auto find = [&](std::vector<Box> boxes, const std::vector<Vec3>& taken = {}) {
        const NavGrid grid(boxes, {0, 0, 0});
        Dice dice(2);
        const auto cover = Cover::find(grid, boxes, grid.nearest({0, 0, 0}), eyes, 1, taken, dice);
        if (cover) {
            const Vec3 at = grid.position(cover->point());
            CHECK(length(at) <= 10 && blocked(boxes, eyes, at + Vec3{0, 0.45f, 0}));
            CHECK(blocked(boxes, eyes, at + Vec3{0, 1.7f, 0}) != cover->low());
            CHECK(!cover->way_in().empty() && cover->way_in().front() == cover->point());
            CHECK(cover->low() == cover->way_out().empty());
            if (!cover->low()) CHECK(!blocked(boxes, eyes, grid.position(cover->way_out().front()) + Vec3{0, 1.45f, 0}));
            for (Vec3 other : taken) CHECK(length(at - other) >= 0.9f);
        }
        return cover;
    };
    CHECK(!find({floor}));  // nothing to hide behind
    CHECK(find({floor, wall}) && !find({floor, wall})->low());
    const auto behind = find({floor, desk});
    CHECK(behind && behind->low());
    if (!behind) return;
    const NavGrid grid({floor, desk}, {0, 0, 0});
    find({floor, desk}, {grid.position(behind->point())});
}

void steps_are_in_order() {
    const NavGrid grid({{{-10, -1, -10}, {10, 0, 10}, {}}}, {0, 0, 0});
    const int here = grid.nearest({0, 0, 0});
    const auto steps = grid.around(here, 2);
    const NavGrid::Field field = grid.distances_to(here);
    CHECK(steps.size() > 100 && steps[0].point == here && steps[0].before == -1);
    for (std::size_t i = 1; i < steps.size(); ++i) {
        CHECK(steps[i].distance >= steps[i - 1].distance && steps[i].distance <= 2 && steps[i].before < static_cast<int>(i));
        CHECK(std::abs(steps[i].distance - field[static_cast<std::size_t>(steps[i].point)]) < 0.001f);
    }
}

// The player stands in a corridor of the 1st floor, and shoots now and then at who is in sight.
void hackers_fight() {
    int covers = 0, low = 0, crouched = 0, peeks = 0, after_cover = 0, hunts = 0, longest_hunt = 0;
    for (std::uint32_t seed = 1; seed <= 6; ++seed) {
        Mission mission(meylan(), seed);
        std::map<int, Tactic> before;
        std::set<int> covered, hunting;
        for (int i = 0; i < 30 * 70 && mission.state() == Mission::State::Playing; ++i) {
            mission.update(kFrame, {kLanding});
            if (i % 45 == 0) mission.hear_shot(kLanding + Vec3{0, 1.6f, 0});
            for (const Gunshot& shot : mission.gunshots()) after_cover += covered.contains(shot.hacker);
            for (std::size_t h = 0; h < mission.hackers().size(); ++h) {
                const Hacker& hacker = mission.hackers()[h];
                if (!hacker.alive()) continue;
                CHECK(hacker.crouch >= 0 && hacker.crouch <= 1);
                if (hacker.kind == HackerKind::Boss) CHECK(hacker.tactic == Tactic::None);
                if (hacker.carries_lolo) CHECK(hacker.tactic == Tactic::None);
                Tactic& last = before[hacker.number];
                if (hacker.tactic != last && hacker.tactic == Tactic::Covered) {
                    ++covers;
                    low += hacker.low;
                    covered.insert(hacker.number);
                    CHECK(hacker.path.empty());
                }
                peeks += hacker.tactic != last && hacker.tactic == Tactic::Peeking;
                crouched += hacker.crouch > 0.9f;
                last = hacker.tactic;
                if (hacker.hunting > 0 && hunting.insert(hacker.number).second) ++hunts;
                if (hacker.sees_player && i % 30 == 0) mission.shoot(hacker.body.feet() + Vec3{0, 0.5f, 1}, {0, 0, -1}, 2, {10, 10});
            }
        }
        longest_hunt = std::max(longest_hunt, static_cast<int>(hunting.size()));
    }
    std::printf("Hackers: %d covers (%d low), %d peeks, %d shots after a cover, %d came to look for the player\n", covers, low, peeks, after_cover, hunts);
    CHECK(covers >= 6 && low > 0 && crouched > 0 && peeks > 0 && after_cover > 0 && hunts >= 3);
}

// Crouched, they are a smaller target.
void crouched_hackers_are_lower() {
    const NavGrid grid({{{-10, -1, -10}, {10, 0, 10}, {}}}, {0, 0, 0});
    const Character body(grid, grid.nearest({0, 0, 0}));
    Hacker hacker;
    CHECK(hacker.lower() == 0);
    hacker.crouch = 1;
    const auto hit = [&](float height, float lower) { return body.head_hit({0, height, 3}, {0, 0, -1}, 1, lower).has_value() || body.body_hit({0, height, 3}, {0, 0, -1}, 1, lower).has_value(); };
    CHECK(hit(1.7f, 0) && !hit(1.7f, hacker.lower()) && hit(1.0f, hacker.lower()) && hit(0.3f, hacker.lower()));
}

// Without a trace of Lolo, they look into many places, on both floors.
void hackers_search_everywhere() {
    std::set<std::pair<int, int>> rooms[2];
    for (std::uint32_t seed = 1; seed <= 12; ++seed) {
        Mission mission(meylan(), seed);
        for (int i = 0; i < 30 * 90 && mission.state() == Mission::State::Playing; ++i) {
            mission.update(kFrame);
            for (const Hacker& hacker : mission.hackers()) {
                const Vec3 at = hacker.body.feet();
                if (hacker.looking <= 0 || at.y < 3) continue;
                rooms[at.y > 6].insert({static_cast<int>(std::floor(at.x / 4)), static_cast<int>(std::floor(at.z / 4))});
            }
        }
    }
    std::printf("Hackers stop to look around in %zu places of the 1st floor, %zu of the 2nd\n", rooms[0].size(), rooms[1].size());
    CHECK(rooms[0].size() >= 5 && rooms[1].size() >= 5);
}

// Each one has a place; the first ones are between the kidnapper and the player.
void escort_has_places() {
    const NavGrid grid({{{-10, -1, -10}, {10, 0, 10}, {}}, {{1, 0, -10}, {1.2f, 3, 10}, {}}}, {0, 0, 0});  // a wall on the right
    const Character kidnapper(grid, grid.nearest({0, 0, 0}));
    const Vec3 threat{-8, 0, 0};
    CHECK(Escort::place(kidnapper, 0, threat).x < -1 && std::abs(Escort::place(kidnapper, 0, threat).z) < 0.01f);
    CHECK(Escort::place(kidnapper, 0, std::nullopt).z < -1);  // ahead
    std::vector<int> taken;
    for (int rank = 0; rank < 6; ++rank) {
        const auto way = Escort::way(grid, grid.nearest({0, 0, 4}), kidnapper, Escort::place(kidnapper, rank, Vec3{8, 0, 0}), taken);
        CHECK(!way.empty());
        if (way.empty()) continue;
        const Vec3 goal = grid.position(way.front());
        CHECK(goal.x < 1);  // not on the other side of the wall
        for (int other : taken) CHECK(length(grid.position(other) - goal) > 0.3f);
        taken.push_back(way.front());
    }
}

// The player watches from eight metres away: how often somebody stands in the way of the shot.
void hackers_protect_the_kidnapper() {
    int seen = 0, shielded = 0, close = 0, guards = 0, shots = 0, kidnappings = 0;
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        Mission mission(meylan(), seed);
        bool before = false;
        float since = 0;
        for (int i = 0; i < 30 * 240 && mission.state() == Mission::State::Playing; ++i) {
            const Hacker* carrier = mission.kidnapper();
            kidnappings += carrier && !before;
            before = carrier != nullptr;
            since = carrier ? since + kFrame : 0;
            if (!carrier) {
                mission.update(kFrame);
                continue;
            }
            const Vec3 chest = carrier->body.feet() + Vec3{0, 1.2f, 0};
            const Vec3 player = carrier->body.feet() + Vec3{std::sin(static_cast<float>(seed)), 0, std::cos(static_cast<float>(seed))} * 8.0f;
            const Vec3 eyes = player + Vec3{0, 1.65f, 0};
            mission.update(kFrame, {player});
            shots += static_cast<int>(mission.gunshots().size());
            carrier = mission.kidnapper();
            if (!carrier || since < 4) continue;  // the time to come
            for (const Hacker& other : mission.hackers()) {
                if (!other.alive() || &other == carrier) continue;
                CHECK(other.tactic == Tactic::None);  // nobody hides
                ++guards;
                close += length(other.body.feet() - carrier->body.feet()) < 4;
            }
            if (mission.hackers().size() < 2 || blocked(meylan().boxes, eyes, chest)) continue;  // alone, or behind a wall
            ++seen;
            const Vec3 way = normalize(chest - eyes);
            shielded += std::any_of(mission.hackers().begin(), mission.hackers().end(), [&](const Hacker& other) {
                return other.alive() && !other.carries_lolo && (other.body.body_hit(eyes, way, other.spec().size) || other.body.head_hit(eyes, way, other.spec().size)) && length(other.body.feet() - player) < 8;
            });
        }
    }
    std::printf("Escort: %d kidnappings, %d%% of the others close by, a shield %d%% of the time, %d shots\n", kidnappings, close * 100 / std::max(1, guards), shielded * 100 / std::max(1, seen), shots);
    CHECK(kidnappings >= 5 && close * 10 > guards * 7 && shielded * 2 > seen && shots > 0);
}

}  // namespace

void tactics_tests() {
    escort_has_places();
    hackers_protect_the_kidnapper();
    steps_are_in_order();
    cover_hides();
    crouched_hackers_are_lower();
    hackers_fight();
    hackers_search_everywhere();
}
