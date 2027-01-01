// The water of the toilets.

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include "game/flood.h"
#include "game/game.h"
#include "game/sound_director.h"
#include "support.h"
#include "tests.h"

namespace {

constexpr float kLate = 10000;  // seconds: all the water is there

Level with_toilet() {
    Level level;
    level.boxes.push_back({{-10, -0.2f, -10}, {10, 0, 10}, {}});
    level.furniture.push_back({"toilet", {0, 0, 0}, {0.7f, 0.8f, 0.4f}, 0, 0, 0, {}});
    level.furniture.push_back({"desk", {5, 0, 5}, {1, 1, 1}, 0, 0, 0, {}});
    return level;
}

void water_comes_further_and_further() {
    CHECK(Flood::reach(0) > 0.5f);  // they overflow already
    for (float t = 0; t < 600; t += 10) CHECK(Flood::reach(t + 10) > Flood::reach(t) && Flood::reach(t) <= 6);
    const Flood flood(with_toilet());
    CHECK(flood.sources().size() == 1);
    CHECK(flood.wet({0.5f, 0, 0}, 0) && !flood.wet({4, 0, 0}, 0) && flood.wet({4, 0, 0}, kLate) && !flood.wet({9, 0, 0}, kLate));
    CHECK(!flood.wet({0.5f, 0.5f, 0}, kLate) && !flood.wet({0.5f, -3, 0}, kLate));  // who jumps, or is on another floor
}

void water_goes_around_the_walls() {
    Level level = with_toilet();
    level.boxes.push_back({{1, 0, -3}, {1.2f, 3, 3}, {}});  // a wall
    level.boxes.push_back({{-2, 0, -3}, {-1.5f, 1, 3}, {}});  // a table
    const Flood flood(level);
    CHECK(!flood.wet({1.1f, 0, 0}, kLate));  // not in the wall
    CHECK(flood.wet({0.8f, 0, 0}, 0) && flood.wet({-2.5f, 0, 0}, kLate));
    float seconds = 0;
    while (seconds < 1000 && !flood.wet({1.5f, 0, 2.5f}, seconds)) ++seconds;
    CHECK(Flood::reach(seconds) > 3.3f);  // by the end of the wall, not through it
    Level hole = with_toilet();
    hole.boxes[0].max.x = 2;  // no floor further
    CHECK(!Flood(hole).wet({2.5f, 0, 0}, kLate));
}

void water_has_a_shape() {
    const Flood flood(meylan());
    CHECK(flood.sources().size() == 9);
    const Flood::Mesh& mesh = flood.mesh();
    CHECK(mesh.places.size() == mesh.ways.size() && mesh.triangles.size() % 3 == 0 && mesh.triangles.size() > 3000);
    CHECK(std::all_of(mesh.triangles.begin(), mesh.triangles.end(), [&](int corner) { return corner >= 0 && corner < static_cast<int>(mesh.places.size()); }));
    CHECK(std::all_of(mesh.ways.begin(), mesh.ways.end(), [](float way) { return way >= 0 && way <= 6; }));
    for (const Flood::Source& source : flood.sources()) {
        CHECK(flood.wet({source.bowl().x, source.base.y, source.bowl().z}, 0));
        CHECK(source.bowl().y > source.base.y + 0.3f && source.bowl().y < source.base.y + 0.6f);
    }
    CHECK(Flood(Level{}).sources().empty() && Flood(Level{}).mesh().places.empty());
}

void water_is_heard() {
    const auto walk = [](Vec3 start) {
        Level level = meylan();
        level.player_drop = 0;
        level.player_start = start;
        level.lolo.reset();  // nobody else to hear
        level.truck_path.clear();
        Game game(level);
        for (float t = 0; t < 30; t += kStep) game.update({}, kStep);  // the time for the water to come
        SoundDirector sounds;
        std::map<std::string, int> heard;
        for (float t = 0; t < 6; t += kStep) {
            Controls controls;
            controls.advance = std::sin(t * 4) > 0 ? 1.0f : -1.0f;  // back and forth
            game.update(controls, kStep);
            for (const SoundCue& cue : sounds.listen(game, kStep, false)) {
                ++heard[cue.name];
                if (cue.name == "water") CHECK(cue.place && !cue.voice());
                if (cue.name == "hero_flood") CHECK(cue.hero);
            }
        }
        return heard;
    };
    auto close = walk({-3.0f, 3.27f, 1.2f});  // in the toilets
    CHECK(close["water"] >= 8 && close["water"] <= 11 && close["splash"] > 0 && close["step"] == 0);
    CHECK(close["hero_flood"] == 1);  // said once
    auto far = walk({4.8f, 0.05f, -3});  // in the entrance hall
    CHECK(far["water"] == 0 && far["splash"] == 0 && far["step"] > 0 && far["hero_flood"] == 0);
}

}  // namespace

void flood_tests() {
    water_comes_further_and_further();
    water_goes_around_the_walls();
    water_has_a_shape();
    water_is_heard();
}
