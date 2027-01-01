// The hackers with a gun, and the health of the player.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "game/debris.h"
#include "game/game.h"
#include "game/sound_director.h"
#include "support.h"
#include "tests.h"

namespace {

constexpr float kFrame = 1.0f / 30;

void health_comes_back() {
    Health health;
    health.hurt(60, {1, 2, 3});
    CHECK(health.left() == 40 && health.pain() == 1 && health.wounds() == 1 && health.from().y == 2);
    for (int i = 0; i < 30 * 3; ++i) health.update(kFrame);
    CHECK(health.left() == 40 && health.pain() == 0);  // not yet
    for (int i = 0; i < 30 * 4; ++i) health.update(kFrame);
    CHECK(health.left() == Health::kAlone && !health.down());
    health.hurt(130, {});
    health.hurt(10, {});
    CHECK(health.down() && health.left() == 0 && health.wounds() == 2);
    for (int i = 0; i < 30 * 20; ++i) health.update(kFrame);
    CHECK(health.down());  // for good
}

// The player stands where they land. They aim long enough to let them hide, and the ones with
// Lolo have no hand left.
void hackers_shoot_at_the_player() {
    for (std::uint32_t seed = 1; seed <= 4; ++seed) {
        Mission mission(meylan(), seed);
        std::map<int, float> aimed;
        std::set<int> armed, shooters;
        int shots = 0;
        for (int i = 0; i < 30 * 60 && mission.state() == Mission::State::Playing; ++i) {
            const Vec3 player = meylan().player_start;
            mission.update(kFrame, {player});
            for (const Gunshot& shot : mission.gunshots()) {
                const auto who = std::find_if(mission.hackers().begin(), mission.hackers().end(), [&](const Hacker& h) { return h.number == shot.hacker; });
                CHECK(who != mission.hackers().end() && who->armed && who->alive() && !who->carries_lolo);
                CHECK(shot.damage == who->gun().damage && shot.weapon == who->gun().weapon);
                CHECK(std::abs(dot(shot.direction, shot.direction) - 1) < 0.001f);
                if (shooters.insert(shot.hacker).second) CHECK(aimed[shot.hacker] > who->gun().aiming - 2 * kFrame);
                ++shots;
            }
            for (const Hacker& hacker : mission.hackers()) {
                if (hacker.armed) armed.insert(hacker.number);
                if (!hacker.armed) CHECK(!hacker.shooting());
                aimed[hacker.number] = std::max(aimed[hacker.number], hacker.aiming);
            }
        }
        CHECK(armed.size() == 2);  // in the first wave
        CHECK(!shooters.empty() && shots >= 2);
    }
}

void hidden_player_is_left_alone() {
    Mission nobody(meylan()), far(meylan());
    for (int i = 0; i < 30 * 60; ++i) {
        nobody.update(kFrame);
        far.update(kFrame, {Vec3{0, -40, 0}});  // under the ground: never seen
        CHECK(nobody.gunshots().empty() && far.gunshots().empty());
    }
}

// Someone who stays in the open is hit, then falls; hearing, seeing and starting again follow.
void player_can_fall() {
    // In some stories, nobody goes by: the first one where they are hit.
    std::uint32_t seed = 0;
    for (bool hit = false; !hit && seed < 12;) {
        Game story(meylan(), ++seed);
        for (float t = 0; t < 200 && !story.lost(); t += kFrame) story.update({}, kFrame);
        hit = story.health().wounds() > 0;
    }
    Game game(meylan(), seed);
    SoundDirector director;
    Debris debris;
    std::map<std::string, int> heard;
    int tracers = 0;
    bool missed = false;
    const float seconds = 200;
    float t = 0;
    for (; t < seconds && !game.lost(); t += kFrame) {
        game.update({}, kFrame);
        if (game.arrival().flying()) CHECK(game.gunfire().empty());
        for (const Gunshot& shot : game.gunfire()) {
            const Vec3 way = shot.to - shot.from;
            CHECK(dot(way, shot.direction) > 0);
        }
        missed = missed || !game.stray().empty();
        debris.follow(game, kFrame);
        tracers += static_cast<int>(std::count_if(debris.pieces().begin(), debris.pieces().end(), [](const Debris::Piece& p) { return p.look == Debris::Look::Tracer; }));
        for (const SoundCue& cue : director.listen(game, kFrame, false)) ++heard[cue.name];
    }
    std::printf("Player in the open: %d wounds, %s after %.0f s\n", game.health().wounds(), game.health().down() ? "down" : "Lolo taken away", t);
    CHECK(game.health().wounds() > 0 && missed && tracers > 0);
    CHECK(heard["aim"] > 0 && heard["shot"] > 0 && heard["wound"] > 0 && heard["lost"] == 1);
}

void down_is_the_end() {
    Game game(meylan());
    play(game, {}, 20);
    CHECK(!game.lost() && game.on_ground());
    const float standing = game.camera().position.y - game.feet().y;
    const_cast<Health&>(game.health()).hurt(100, {});
    CHECK(game.lost() && !game.won());
    const Vec3 before = game.feet();
    Controls run;
    run.advance = 1;
    run.shoot = true;
    play(game, run, 2);
    CHECK(game.feet().x == before.x && game.feet().z == before.z && game.shots() == 0);
    CHECK(game.camera().position.y - game.feet().y < standing - 1);
    for (const Hacker& hacker : game.mission()->hackers()) CHECK(!hacker.shooting() && hacker.flash == 0);
    Controls again;
    again.restart = true;
    game.update(again, kStep);
    CHECK(!game.lost() && game.health().left() == Health::kFull);
}

}  // namespace

void gunfire_tests() {
    health_comes_back();
    hackers_shoot_at_the_player();
    hidden_player_is_left_alone();
    player_can_fall();
    down_is_the_end();
}
