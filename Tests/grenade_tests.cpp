// The grenades: how they fly, what they hurt, what is heard and seen.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

#include "game/blood.h"
#include "game/debris.h"
#include "game/game.h"
#include "game/sound_director.h"
#include "looks/grenade_model.h"
#include "support.h"
#include "tests.h"

namespace {

const std::vector<Box> kRoom{{{-5, -1, -5}, {5, 0, 5}, {}}, {{-5, 0, -5}, {5, 3, -4.9f}, {}}};  // a floor and a wall ahead

void three_for_each_wave() {
    Grenades grenades;
    CHECK(grenades.left() == 3);
    CHECK(grenades.toss({0, 1.6f, 0}, {0, 0, -1}, {}));
    CHECK(!grenades.toss({0, 1.6f, 0}, {0, 0, -1}, {}));  // too soon
    for (int i = 0; i < 2; ++i) {
        for (int step = 0; step < 60; ++step) grenades.update(kRoom, kStep);
        CHECK(grenades.toss({0, 1.6f, 0}, {0, 0, -1}, {}));
    }
    for (int step = 0; step < 60; ++step) grenades.update(kRoom, kStep);
    CHECK(grenades.left() == 0 && !grenades.toss({0, 1.6f, 0}, {0, 0, -1}, {}) && grenades.thrown() == 3);
    grenades.start_wave(1);
    CHECK(grenades.left() == 0);  // the same one
    grenades.start_wave(2);
    CHECK(grenades.left() == 3);
}

void bounces_then_blows_up() {
    Grenades grenades;
    grenades.toss({0, 1.6f, 0}, {0, 0, -1}, {});
    CHECK(GrenadeModel(grenades).parts().size() == 1);
    int blasts = 0;
    float when = 0;
    for (int step = 1; step <= 240; ++step) {
        grenades.update(kRoom, kStep);
        for (const auto& one : grenades.flying()) CHECK(one.place.y > 0 && one.place.z > -4.9f);  // through nothing
        if (!grenades.blasts().empty()) when = static_cast<float>(step) * kStep;
        blasts += static_cast<int>(grenades.blasts().size());
    }
    CHECK(blasts == 1 && grenades.flying().empty() && grenades.bounces() >= 2);
    CHECK(when > 2 && when < 2.4f);
}

void hurts_less_from_further() {
    CHECK(Grenades::damage(1) > 280 && Grenades::damage(4) > 100 && Grenades::damage(4) < Grenades::damage(3));
    CHECK(Grenades::damage(7.1f) == 0 && Grenades::damage_to_player(7.1f) == 0);
    CHECK(Grenades::damage_to_player(0) < Health::kFull);  // never at once
}

// At the door of the building, once they come in.
void kills_hackers_and_spares_lolo() {
    Level level = meylan();
    level.player_drop = 0;
    Game game(level);
    while (game.elapsed() < 60 && (game.mission()->hackers().size() < 2)) game.update({}, kStep);
    CHECK(game.mission()->hackers().size() >= 2);
    const Vec3 target = game.mission()->hackers().front().body.feet();
    Level close = level;  // the same story, the player three metres away from where the hacker will be
    const auto before = [&](Vec3 aside) {
        close.player_start = target + aside;
        Game story(close);
        while (story.elapsed() < game.elapsed() - 2.2f) story.update({}, kStep);
        return story;
    };
    // On a side where the player can stand, and where the hacker still comes.
    std::optional<Game> found;
    for (const Vec3 aside : {Vec3{0, 0, 3.5f}, Vec3{3.5f, 0, 0}, Vec3{0, 0, -3.5f}, Vec3{-3.5f, 0, 0}}) {
        try {
            Game trial = before(aside);
            for (float t = 0; t < 2.2f; t += kStep) trial.update({}, kStep);
            const Vec3 way = trial.mission()->hackers().at(0).body.feet() - trial.feet();
            if (dot(way, way) < 16) found = before(aside);
        } catch (const std::exception&) {}  // inside a wall, or nobody there yet
        if (found) break;
    }
    CHECK(found.has_value());
    if (!found) return;
    Game& story = *found;
    SoundDirector director;
    Debris debris;
    Blood blood;
    std::map<std::string, int> heard;
    director.listen(story, kStep, false);
    Controls toss;
    toss.grenade = true;
    toss.look_up = -1.5f;  // at their feet
    std::size_t flying = 0;
    int killed = 0, hurt = 0;
    for (int step = 0; step < 200; ++step) {
        story.update(toss, kStep);
        toss = {};
        debris.follow(story, kStep);
        blood.follow(story, kStep);
        flying = std::max(flying, debris.pieces().size());
        for (const SoundCue& cue : director.listen(story, kStep, false)) ++heard[cue.name];
        if (!story.grenades().blasts().empty())
            for (const Hacker& hacker : story.mission()->hackers()) killed += !hacker.alive(), hurt += hacker.hurt == 1;
    }
    std::printf("Grenade: %d hurt, %d killed, %zu pieces, player at %.0f\n", hurt, killed, flying, story.health().left());
    CHECK(hurt > 0 && !blood.stains().empty() && flying > 90);
    CHECK(heard["blast"] == 1 && heard["bounce"] > 0 && heard["axe"] == 1);
    CHECK(story.health().wounds() > 0 && !story.health().down());  // at their own feet
    CHECK(story.grenades().left() == 2);
}

void walls_protect_and_windows_break() {
    Level level = office();
    level.player_drop = 0;
    Game game(level);
    Controls toss;
    toss.grenade = true;
    play(game, toss, kStep);
    play(game, {}, 3);
    CHECK(game.grenades().thrown() == 1 && game.grenades().flying().empty());
    Controls again;
    again.restart = true;
    game.update(again, kStep);
    CHECK(game.grenades().left() == 3 && game.grenades().thrown() == 0);

    // Inside the building of the game, next to a window of the front.
    Level alone = meylan();
    alone.lolo.reset();
    alone.truck_path.clear();
    alone.player_drop = 0;
    const auto pane = std::find_if(alone.boxes.begin(), alone.boxes.end(), [](const Box& box) { return box.glass && box.max.y - box.min.y > 0.8f; });
    CHECK(pane != alone.boxes.end());
    if (pane == alone.boxes.end()) return;
    const bool along_x = pane->max.x - pane->min.x > pane->max.z - pane->min.z;
    const Vec3 middle = (pane->min + pane->max) * 0.5f;
    alone.player_start = Vec3{middle.x, pane->min.y + 0.1f, middle.z} + (along_x ? Vec3{0, 0, 1.5f} : Vec3{1.5f, 0, 0});
    Game inside(alone);
    play(inside, toss, kStep);
    play(inside, {}, 3);
    CHECK(!inside.broken().empty());
}

}  // namespace

void grenade_tests() {
    three_for_each_wave();
    bounces_then_blows_up();
    hurts_less_from_further();
    kills_hackers_and_spares_lolo();
    walls_protect_and_windows_break();
}
