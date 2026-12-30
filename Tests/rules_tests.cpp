// Tests of the game rules, without Unreal. Run them with tools/test.sh.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>

#include "game/game.h"
#include "game/landscape.h"
#include "game/light_finder.h"
#include "game/materials.h"
#include "game/sound_director.h"
#include "game/voice_lines.h"
#include "looks/character_model.h"
#include "looks/vehicle_model.h"
#include "looks/weapon_model.h"

namespace {

int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            ++failures;                                                           \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
        }                                                                         \
    } while (false)

const Level& office() {
    static const Level level = Level::load("Content/Data/office.map");
    return level;
}

// The files that become /Game/Sounds: at least one for each name, numbered from 1.
bool has_sound(const std::string& name) { return std::filesystem::exists("Import/sounds/" + name + "_1.wav"); }

constexpr float kStep = 1.0f / 60;

void play(Game& game, const Controls& controls, float seconds) {
    for (float t = 0; t < seconds; t += kStep) game.update(controls, kStep);
}

bool inside(const Box& box, Vec3 p) {
    for (int axis = 0; axis < 3; ++axis)
        if (p[axis] <= box.min[axis] || p[axis] >= box.max[axis]) return false;
    return true;
}

void ray_meets_box() {
    const Box box{{-1, -1, -5}, {1, 1, -4}, {}};
    CHECK(box.hit_by_ray({}, {0, 0, -1}) == 4.0f);
    CHECK(!box.hit_by_ray({}, {0, 0, 1}));   // behind
    CHECK(!box.hit_by_ray({3, 0, 0}, {0, 0, -1}));  // beside
}

void player_stands_and_jumps() {
    Game game(office());
    play(game, {}, 1);
    CHECK(game.on_ground());
    CHECK(std::abs(game.feet().y) < 0.01f);

    Controls jump;
    jump.jump = true;
    game.update(jump, kStep);
    play(game, {}, 0.3f);
    CHECK(game.feet().y > 0.5f);
    play(game, {}, 1);
    CHECK(game.on_ground());
}

// Running and jumping in every direction must never lead into or out of the walls.
void player_stays_in_the_office() {
    for (int i = 0; i < 32; ++i) {
        Game game(office());
        Controls turn;
        turn.turn = static_cast<float>(i) * 0.2f;
        game.update(turn, kStep);
        Controls run;
        run.advance = 1;
        run.run = run.jump = true;
        run.turn = 0.002f * static_cast<float>(i % 5);
        for (int frame = 0; frame < 1200; ++frame) {
            game.update(run, i % 2 ? kStep : 1.0f);  // also with very slow frames
            const Vec3 p = game.feet();
            CHECK(std::abs(p.x) < 12 && std::abs(p.z) < 8 && p.y > -0.01f && p.y < 3);
            for (const Box& box : game.level().boxes) CHECK(!inside(box, p + Vec3{0, 0.9f, 0}));
        }
    }
}

// Up the east stairs of the real building, from the 1st floor to the 2nd one.
void player_climbs_the_stairs() {
    const float kStorey = 3.25f;
    Level level = Level::load("Content/Data/meylan.map");
    level.player_start = {5.6f, 0, -0.7f};  // in front of the first flight, looking east
    level.player_yaw = 1.5708f;
    level.player_drop = 0;
    Game game(level);
    play(game, {}, 0.2f);

    Controls walk;
    walk.advance = 1;
    play(game, walk, 1.6f);
    CHECK(std::abs(game.feet().y - kStorey / 2) < 0.05f);  // on the landing

    Controls right;
    right.strafe = 1;
    play(game, right, 0.6f);
    Controls back;
    back.advance = -1;
    play(game, back, 1.6f);
    CHECK(std::abs(game.feet().y - kStorey) < 0.05f);
    CHECK(game.on_ground());
}

// A desk is too high to be climbed without jumping.
void player_does_not_climb_furniture() {
    Level level;
    level.boxes = {{{-9, -1, -9}, {9, 0, 9}, {}}, {{-9, 0, -3}, {9, 0.7f, -2}, {}}};
    level.targets = {{{0, 5, 0}, {1, 6, 1}, {}}};
    Game game(level);
    Controls walk;
    walk.advance = 1;
    play(game, walk, 2);
    CHECK(game.feet().y < 0.01f);
    CHECK(game.feet().z > -2);
}

void aim(Game& game, Vec3 at) {
    const Camera eyes = game.camera();
    const Vec3 d = at - eyes.position;
    Controls c;
    c.turn = std::atan2(d.x, -d.z) - eyes.yaw;
    c.look_up = std::atan2(d.y, std::hypot(d.x, d.z)) - eyes.pitch;
    game.update(c, 0);
}

void shots_hit_or_leave_a_mark() {
    Game game(office());
    play(game, {}, 1);
    Controls shoot;
    shoot.shoot = true;

    aim(game, {1.5f, 1.5f, 8});  // the wall behind
    game.update(shoot, kStep);
    CHECK(game.impacts().size() == 1);
    CHECK(game.targets_hit() == 0);
    game.update(shoot, kStep);  // too early for a second shot
    CHECK(game.impacts().size() == 1);

    // From the start, at least one target is in sight and one is behind a wall.
    int hit = 0;
    for (const Box& target : office().targets) {
        aim(game, (target.min + target.max) * 0.5f);
        play(game, {}, 0.5f);
        const int before = game.targets_hit();
        game.update(shoot, kStep);
        hit += game.targets_hit() - before;
    }
    CHECK(hit > 0);
    CHECK(hit < game.targets_total());

    Controls restart;
    restart.restart = true;
    game.update(restart, kStep);
    CHECK(game.targets_hit() == 0);
    CHECK(game.impacts().empty());
}

// A block of 1 m x 2 m x 3 m as TrenchBroom writes it, from the point (64, 128, 0).
const std::string kBlock = R"({
( 64 128 0 ) ( 64 129 0 ) ( 64 128 1 ) office/wood 0 0 0 1 1
( 64 128 0 ) ( 64 128 1 ) ( 65 128 0 ) office/wood 0 0 0 1 1
( 64 128 0 ) ( 65 128 0 ) ( 64 129 0 ) office/wood 0 0 0 1 1
( 128 256 192 ) ( 128 257 192 ) ( 129 256 192 ) office/wood 0 0 0 1 1
( 128 256 192 ) ( 129 256 192 ) ( 128 256 193 ) office/wood 0 0 0 1 1
( 128 256 192 ) ( 128 256 193 ) ( 128 257 192 ) office/wood 0 0 0 1 1
}
)";

std::vector<MapEntity> read_map(const std::string& text) {
    std::istringstream input(text);
    return MapLoader(input, "test.map").load();
}

// The error given for a map, or nothing if it is accepted.
std::string map_error(const std::string& text) {
    try {
        read_map(text);
        return "";
    } catch (const std::runtime_error& error) {
        return error.what();
    }
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
    return text.replace(text.find(from), from.size(), to);
}

void map_is_read() {
    const auto entities = read_map("// a comment\n{\n\"classname\" \"worldspawn\"\n" + kBlock + "}\n");
    CHECK(entities.size() == 1);
    CHECK(entities[0].property("classname") == "worldspawn");
    CHECK(entities[0].property("missing").empty());
    CHECK(entities[0].blocks.size() == 1);
    const MapBlock& block = entities[0].blocks[0];
    CHECK(block.material == "wood");
    // North (+Y in the map) is -Z in the game.
    CHECK(block.min.x == 1 && block.min.y == 0 && block.min.z == -4);
    CHECK(block.max.x == 2 && block.max.y == 3 && block.max.z == -2);

    // The Valve format has [ ] around the texture axes.
    const std::string valve = replaced(kBlock, "wood 0 0 0 1 1", "wood [ 0 -1 0 0 ] [ 0 0 -1 0 ] 0 1 1");
    CHECK(map_error("{\n" + valve + "}\n").empty());
}

void map_mistakes_are_told() {
    const auto told = [](const std::string& text, const char* message) {
        return map_error(text).find(message) != std::string::npos;
    };
    CHECK(told("{\n" + replaced(kBlock, "( 64 129 0 )", "( 70 129 0 )") + "}\n", "test.map:2: this block is not straight"));
    CHECK(told("{\n" + replaced(kBlock, "wood", "metal") + "}\n", "several materials"));
    CHECK(told("{\n" + replaced(kBlock, "64", "abc") + "}\n", "expected a number"));
    CHECK(told("{\n" + kBlock, "unexpected end of file"));
    CHECK(told("{\n\"classname\" \"world\n}\n", "missing closing quote"));
}

void level_needs_a_start_and_a_target() {
    const std::string start = "{\n\"classname\" \"info_player_start\"\n\"origin\" \"64 128 32\"\n\"angle\" \"0\"\n}\n";
    const std::string target = "{\n\"classname\" \"target\"\n\"origin\" \"0 0 64\"\n}\n";
    const auto refused = [](const std::string& text) {
        try {
            Level::build(read_map(text), {});
            return false;
        } catch (const std::runtime_error&) {
            return true;
        }
    };
    CHECK(refused(start));
    CHECK(refused(target));
    CHECK(refused(start + start + target));

    const Level level = Level::build(read_map(start + target), {});
    CHECK(level.player_start.x == 1 && level.player_start.y == 0.5f && level.player_start.z == -2);
    CHECK(std::abs(level.player_yaw - 1.5708f) < 0.001f);  // east is to the right of north
    CHECK(level.targets[0].min.y == 1 && level.targets[0].max.y == 1.25f);
}

void texts_are_read() {
    const std::string text =
        "{\n\"classname\" \"floor_text\"\n\"origin\" \"64 0 0\"\n\"angle\" \"90\"\n"
        "\"text\" \"SERVER\\nROOM\"\n\"size\" \"32\"\n\"color\" \"1 0.5 0\"\n}\n";
    const std::string others =
        "{\n\"classname\" \"info_player_start\"\n\"origin\" \"0 0 0\"\n}\n"
        "{\n\"classname\" \"target\"\n\"origin\" \"0 0 64\"\n}\n";
    const Level level = Level::build(read_map(others + text), {});
    CHECK(level.labels.size() == 1);
    CHECK(level.labels[0].text == "SERVER\nROOM");
    CHECK(level.labels[0].position.x == 1 && level.labels[0].size == 0.5f);
    CHECK(level.labels[0].yaw == 0 && level.labels[0].color.y == 0.5f);

    bool refused = false;
    try {
        Level::build(read_map(others + replaced(text, "\"32\"", "\"0\"")), {});
    } catch (const std::runtime_error&) {
        refused = true;
    }
    CHECK(refused);
}

const Level& meylan() {
    static const Level level = Level::load("Content/Data/meylan.map");
    return level;
}

// Shoots all the hackers in the head, from one metre away.
void shoot_everybody(Mission& mission) {
    for (std::size_t i = 0; i < mission.hackers().size(); ++i) {
        const Hacker& hacker = mission.hackers()[i];
        if (hacker.alive()) mission.shoot(hacker.body.feet() + Vec3{0, 1.65f, 1}, {0, 0, -1}, 2);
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
}

void hackers_are_hit() {
    Mission mission(meylan());
    while (mission.hackers().empty()) mission.update(1.0f / 30);
    const Vec3 feet = mission.hackers()[0].body.feet();
    const Vec3 at_body = feet + Vec3{0, 1, 1};
    CHECK(!mission.shoot(at_body, {0, 0, -1}, 0.5f));  // a wall in between
    CHECK(!mission.shoot(at_body, {0, 0, 1}, 9));      // the other way
    CHECK(mission.shoot(at_body, {0, 0, -1}, 9).has_value());
    CHECK(mission.hackers()[0].alive());
    mission.shoot(at_body, {0, 0, -1}, 9);
    CHECK(!mission.hackers()[0].alive());
    CHECK(!mission.shoot(at_body, {0, 0, -1}, 9));  // already down
}

// Whether a line is refused in a file of materials.
bool material_refused(const std::string& line) {
    const std::string path = "Intermediate/Tests/materials.txt";
    std::ofstream(path) << line << "\n";
    try {
        Materials::load(path);
        return false;
    } catch (const std::runtime_error&) {
        return true;
    }
}

// The surroundings are only drawn; the furniture and the panes are solid.
void scenery_is_not_solid() {
    const Level& level = meylan();
    CHECK(!level.scenery.empty());
    CHECK(std::any_of(level.boxes.begin(), level.boxes.end(), [](const Box& box) { return box.glass; }));
    CHECK(std::none_of(level.scenery.begin(), level.scenery.end(), [](const Box& box) { return box.glass; }));
    // The lawn goes much farther than the walls: it must not be among the solid blocks.
    CHECK(std::all_of(level.boxes.begin(), level.boxes.end(), [](const Box& box) { return std::abs(box.min.x) < 23; }));
    CHECK(std::any_of(level.outside.begin(), level.outside.end(), [](const Box& box) { return box.max.x > 100; }));
}

// Two rooms of 4 m side by side, 3 m high, with an opening to the south of the second one.
void lights_stay_in_their_room() {
    Level level;
    const auto add = [&](Vec3 min, Vec3 max, Glow glow = Glow::None) {
        Box box{min, max, {1, 1, 1}};
        box.surface.glow = glow;
        level.boxes.push_back(box);
    };
    add({0, -0.2f, 0}, {8.1f, 0, 4});       // floor
    add({0, 3, 0}, {8.1f, 3.2f, 4});        // ceiling
    add({-0.1f, 0, 0}, {0, 3, 4});          // walls
    add({4, 0, 0}, {4.1f, 3, 4});
    add({8.1f, 0, 0}, {8.2f, 3, 4});
    add({-0.1f, 0, -0.1f}, {8.2f, 3, 0});
    add({-0.1f, 0, 4}, {4.1f, 3, 4.1f});
    add({1.7f, 2.95f, 1.7f}, {2.3f, 3, 2.3f}, Glow::Lamp);
    add({5.7f, 2.95f, 1.7f}, {6.3f, 3, 2.3f}, Glow::Lamp);

    const Vec3 south = normalize({0, 1, 1});
    const LightFinder finder(level, south);
    const auto& lights = finder.lights();
    CHECK(lights.size() > 2);
    CHECK(lights[0].kind == RoomLight::Kind::Panel && lights[1].kind == RoomLight::Kind::Panel);
    CHECK(lights[0].min.x > -0.1f && lights[0].max.x > 3.9f && lights[0].max.x < 4.1f);
    CHECK(lights[1].min.x > 4.0f && lights[1].max.x < 8.2f);
    CHECK(lights[0].min.y < 0 && lights[0].min.y > -0.2f);
    // The sun only gets into the open room, and its bounce stays there.
    for (std::size_t i = 2; i < lights.size(); ++i) {
        CHECK(lights[i].kind == RoomLight::Kind::Bounce);
        CHECK(lights[i].center.x > 4.1f && lights[i].min.x > 4.0f && lights[i].power > 0);
    }
}

// Every named room of the office has light.
void rooms_are_lit() {
    const Level& level = meylan();
    const LightFinder finder(level, normalize({0.35f, 0.8f, -0.5f}));
    for (const Label& label : level.labels) {
        const Vec3 p = label.position;
        if (label.text == "ENTRANCE" || p.y > 6) continue;  // outside, or on the roof
        CHECK(std::any_of(finder.lights().begin(), finder.lights().end(), [&](const RoomLight& light) {
            return light.kind == RoomLight::Kind::Panel && p.x > light.min.x && p.x < light.max.x && p.y > light.min.y &&
                   p.y < light.max.y && p.z > light.min.z && p.z < light.max.z;
        }));
    }
    for (Glow glow : {Glow::Code, Glow::Desktop, Glow::Alert})
        CHECK(std::any_of(level.boxes.begin(), level.boxes.end(), [&](const Box& box) { return box.surface.glow == glow; }));
}

void weapon_moves_with_the_player() {
    WeaponMotion still;
    for (int i = 0; i < 60; ++i) still.update(0, 0, 0, kStep);
    CHECK(still.swing_x() == 0 && still.swing_y() == 0 && still.late_turn() == 0);

    WeaponMotion walking;
    float left = 0, right = 0;
    for (int i = 0; i < 240; ++i) {
        walking.update(0, 0, 4, kStep);
        left = std::min(left, walking.swing_x());
        right = std::max(right, walking.swing_x());
        CHECK(walking.swing_y() <= 0);
    }
    CHECK(left < -0.009f && right > 0.009f && right < 0.013f);

    // Late behind a turn, never too much, then back in place.
    WeaponMotion turning;
    turning.update(0.05f, 0, 0, kStep);
    CHECK(turning.late_turn() > 0.02f);
    turning.update(3, -3, 0, kStep);
    CHECK(turning.late_turn() < 0.1f && turning.late_look() > -0.1f);
    for (int i = 0; i < 60; ++i) turning.update(0, 0, 0, kStep);
    CHECK(std::abs(turning.late_turn()) < 0.001f);
}

void materials_have_a_surface() {
    const Materials materials = Materials::load("Content/Data/materials.txt");
    const Material wood = materials.find("wood");
    CHECK(wood.surface.relief == Relief::Wood && !wood.tiled);
    CHECK(wood.surface.roughness > 0.44f && wood.surface.roughness < 0.46f);
    // Only the wood has a grain: metal and plastic are plain.
    for (const char* plain : {"metal", "dark", "white", "wall"}) CHECK(materials.find(plain).surface.relief == Relief::None);
    CHECK(materials.find("metal").surface.metallic > 0);
    CHECK(materials.find("ceiling").panels && !wood.panels);
    CHECK(materials.find("poster_alps").surface.poster == Poster::Alps && wood.surface.poster == Poster::None);
    CHECK(material_refused("a 1 1 1 poster=cat"));
    CHECK(wood.shape == Shape::Box && materials.find("coffee").shape == Shape::Cylinder);
    CHECK(materials.find("seat").shape == Shape::Round && materials.find("seat").round > 0.02f);
    CHECK(material_refused("a 1 1 1 shape=star") && material_refused("a 1 1 1 shape=round") && material_refused("a 1 1 1 round=2"));
    CHECK(materials.find("carpet").tiled);
    CHECK(materials.find("lamp").surface.glow == Glow::Lamp && wood.surface.glow == Glow::None);
    CHECK(material_refused("a 1 1 1 glow=neon"));
    CHECK(materials.find("glass").glass && !wood.glass);
    CHECK(materials.find("grass").surface.relief == Relief::Grass);
    CHECK(!material_refused("a 1 1 1"));
    CHECK(!material_refused("a 1 1 1 rough=0.5 tiled metal=1 relief=none"));
    CHECK(material_refused("a 1 1"));
    CHECK(material_refused("a 1 1 1 rough=2"));
    CHECK(material_refused("a 1 1 1 rough=x"));
    CHECK(material_refused("a 1 1 1 relief=marble"));
    CHECK(material_refused("a 1 1 1 shiny"));
}

// Only the furniture has bevels, never more than a quarter of the thinnest side.
void furniture_is_bevelled() {
    const Level level = Level::load("Content/Data/meylan.map");
    int bevelled = 0, shaped = 0;
    for (const Box& box : level.boxes) {
        const Vec3 size = box.max - box.min;
        const float thinnest = std::min({size.x, size.y, size.z});
        bevelled += box.shape == Shape::Box && box.bevel > 0;
        // The round shapes are in the map too; the radius of a round box always fits in it.
        if (box.shape == Shape::Box) CHECK(box.bevel <= thinnest / 4 + 1e-6f);
        else if (box.shape == Shape::Round) CHECK(box.bevel > 0 && box.bevel < thinnest / 2);
        else CHECK(box.bevel == 0);
        shaped += box.shape != Shape::Box;
    }
    CHECK(bevelled > 1000 && bevelled < static_cast<int>(level.boxes.size()));
    for (const Box& box : level.scenery) CHECK(box.shape == Shape::Round || box.bevel == 0);
    CHECK(shaped > 1000);
}

// A furniture with a model keeps its blocks to stop the player, and shows the model in their place.
void models_replace_blocks() {
    const Level level = Level::load("Content/Data/meylan.map");
    int hidden = 0;
    std::size_t outside = 0;
    Vec3 low = level.boxes[0].min, high = level.boxes[0].max;
    for (const Box& box : level.boxes) {
        hidden += box.hidden;
        for (int axis = 0; axis < 3; ++axis) {
            low[axis] = std::min(low[axis], box.min[axis]);
            high[axis] = std::max(high[axis], box.max[axis]);
        }
    }
    CHECK(hidden > 500 && level.models.size() > 100000 && level.models.size() % 3 == 0);
    for (const ModelVertex& v : level.models) {
        CHECK(std::abs(dot(v.normal, v.normal) - 1) < 0.01f);
        bool inside = true;
        for (int axis = 0; axis < 3; ++axis) inside = inside && v.position[axis] > low[axis] - 0.01f && v.position[axis] < high[axis] + 0.01f;
        outside += !inside;
    }
    // The furniture one by one: the corners of each piece are together, in its room.
    CHECK(level.furniture.size() > 300);
    for (const ModelPlace& place : level.furniture) {
        CHECK(place.count > 0 && place.first + place.count <= level.models.size());
        const bool sideways = std::abs(std::sin(place.yaw)) > 0.5f;
        const float wide = sideways ? place.size.z : place.size.x, deep = sideways ? place.size.x : place.size.z;
        bool fits = true;
        for (std::size_t i = place.first; i < place.first + place.count; ++i) {
            const Vec3 p = level.models[i].position - place.base;
            fits = fits && std::abs(p.x) < wide / 2 + 0.01f && std::abs(p.z) < deep / 2 + 0.01f && p.y > -0.01f && p.y < place.size.y + 0.01f;
        }
        CHECK(fits);
    }

    // Only the land goes further than the blocks of the map.
    CHECK(outside > 0 && outside <= Landscape({}, 125).triangles().size());

    ModelLibrary models("Content/Data/models");
    const Model& chair = models.find("chairDesk");
    CHECK(chair.size.y > 0.5f && chair.materials.size() == 2 && &chair == &models.find("chairDesk"));
    for (const char* wrong : {"nothing", "../materials", ""}) {
        bool refused = false;
        try {
            models.find(wrong);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        CHECK(refused);
    }
}

// The land starts under the flat ground, climbs to mountains, and stays lower along the valley.
void landscape_surrounds_the_place() {
    const Landscape land({10, 2, -5}, 100);
    for (float angle = 0; angle < 6.28f; angle += 0.1f)
        CHECK(land.height(10 + 100 * std::cos(angle), -5 + 100 * std::sin(angle)) < 0);
    float across = 0, along = 0;
    for (float r = 1500; r < 3000; r += 50) {
        across = std::max(across, land.height(10 + r * 0.7f, -5 + r * 0.7f));
        along = std::max(along, land.height(10 + r * 0.7f, -5 - r * 0.7f));
    }
    CHECK(across > 500 && along < across);

    const auto triangles = land.triangles();
    CHECK(triangles.size() > 10000 && triangles.size() % 3 == 0);
    for (const ModelVertex& v : triangles) {
        CHECK(v.normal.y > 0 && std::abs(dot(v.normal, v.normal) - 1) < 0.01f);
        CHECK(std::hypot(v.position.x - 10, v.position.z + 5) > 99);
    }
    CHECK(Level::load("Content/Data/meylan.map").models.size() > triangles.size());
}

// Everything the game asks for has a sound, and Lolo only starts a line when the last one is over or cut on purpose.
void sounds_follow_the_story() {
    std::map<std::string, int> heard;
    const auto play = [&](Game& game, SoundDirector& director, float seconds, bool shoot) {
        float talking = 0;
        for (float t = 0; t < seconds; t += 1.0f / 30) {
            Controls controls;
            controls.shoot = shoot;
            controls.advance = 1;
            game.update(controls, 1.0f / 30);
            talking -= 1.0f / 30;
            const auto cues = director.listen(game, 1.0f / 30, talking > 0);
            const bool voice = talking > 0 || std::any_of(cues.begin(), cues.end(), [](const SoundCue& cue) { return cue.voice(); });
            for (const SoundCue& cue : cues) {
                CHECK(cue.voice() || !voice || cue.volume <= 0.15f);  // the noises leave room for the voices
                ++heard[cue.name];
                CHECK(has_sound(cue.name));
                CHECK(cue.volume > 0 && cue.volume <= 1);
                CHECK(cue.lolo == cue.name.starts_with("lolo_") && (!cue.lolo || cue.place));
                CHECK(cue.hero == cue.name.starts_with("hero_"));
                if (!cue.voice()) continue;
                CHECK(talking <= 0 || (cue.name != "lolo_help" && cue.name != "lolo_brave"));
                talking = 3;
            }
        }
    };
    Game game(meylan());
    SoundDirector director;
    CHECK(director.listen(game, 0, false).empty());
    play(game, director, 25, true);
    CHECK(heard["hero_jump"] == 1);  // out of the helicopter, once
    CHECK(heard["shot"] == game.shots() && game.shots() > 100);
    CHECK(heard["wall"] > 0 && heard["lolo_help"] > 0 && heard["alarm"] == 1 && heard["step"] > 0);
    for (const char* name : {"rotor", "engine", "parachute", "landing", "truck_doors"}) CHECK(heard[name] > 0);
    play(game, director, 150, false);
    CHECK(game.lost() && heard["danger"] == 1 && heard["lolo_kidnapped"] > 1 && heard["lolo_brave"] > 0);
    CHECK(heard["punch"] > 0 && has_sound("lolo_punch"));
    CHECK(heard["lost"] == 1 && heard["lolo_lost"] == 1 && heard["won"] == 0);

    // A new game starts again, without the sounds of the end of the last one.
    Controls again;
    again.restart = true;
    game.update(again, 1.0f / 30);
    CHECK(director.listen(game, 1.0f / 30, false).empty());
    heard.clear();
    play(game, director, 3.5f, false);
    CHECK(heard["hero_jump"] == 1 && heard["lolo_help"] == 0);  // Lolo waits for the player to finish
    play(game, director, 6, false);
    CHECK(heard["lolo_help"] == 1 && heard["lost"] == 0 && heard["lolo_lost"] == 0);
    for (const char* name : {"hit", "down", "won", "lolo_freed", "lolo_relieved", "lolo_won"})
        CHECK(has_sound(name));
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

// Down from the helicopter while the hackers get out of the truck, then on foot into the building.
void player_lands_and_enters() {
    Game game(meylan());
    CHECK(game.arrival().phase() == Arrival::Phase::Aboard && game.feet().y > 40);
    float seconds = 0;
    while (game.arrival().flying() && seconds < 60) {
        game.update({}, kStep);
        seconds += kStep;
    }
    CHECK(seconds > 10 && seconds < 25);
    CHECK(!game.mission()->hackers().empty());  // seen from the air
    const Vec3 off = game.feet() - meylan().player_start;
    CHECK(std::hypot(off.x, off.z) < 1 && game.on_ground());

    Controls faster;
    faster.run = true;
    Game hurried(meylan());
    float shorter = 0;
    for (; hurried.arrival().flying() && shorter < 60; shorter += kStep) hurried.update(faster, kStep);
    CHECK(shorter < seconds - 3);

    // Through the entrance, over the step.
    Level level = meylan();
    level.player_drop = 0;
    level.player_start = {3.25f, -0.23f, -12.6f};
    level.player_yaw = 3.14159f;  // south
    Game visitor(level);
    Controls walk;
    walk.advance = 1;
    play(visitor, walk, 1.2f);
    CHECK(visitor.feet().z > -9 && visitor.feet().y >= 0);

    // Nobody leaves the surroundings.
    for (int i = 0; i < 8; ++i) {
        Game runner(level);
        Controls run;
        run.advance = 1;
        run.run = true;
        run.turn = static_cast<float>(i) * 0.785f;
        runner.update(run, kStep);
        run.turn = 0;
        play(runner, run, 15);
        CHECK(std::abs(runner.feet().x) < 34 && std::abs(runner.feet().z) < 40 && runner.feet().y > -0.5f);
    }
}

// Lolo leaves the desk for a hiding place, and a punch hurts only a little.
void lolo_hides_and_punches() {
    Mission mission(meylan());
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

bool close(Vec3 a, Vec3 b) { return dot(a - b, a - b) < 1e-6f; }

Vec3 moved(const Mat4& m, Vec3 p) {
    Vec3 out;
    for (int i = 0; i < 3; ++i) {
        const auto row = static_cast<std::size_t>(i);
        out[i] = m.m[row] * p.x + m.m[4 + row] * p.y + m.m[8 + row] * p.z + m.m[12 + row];
    }
    return out;
}

void matrices_move_points() {
    constexpr float kQuarter = 1.5707963f;
    CHECK(close(moved(translation({1, 2, 3}), {1, 1, 1}), {2, 3, 4}));
    CHECK(close(moved(scaling(2, 3, 4), {1, 1, 1}), {2, 3, 4}));
    CHECK(close(moved(rotation_y(kQuarter), {0, 0, -1}), {1, 0, 0}));  // to the right
    CHECK(close(moved(rotation_x(kQuarter), {0, 1, 0}), {0, 0, 1}));
    // The one on the right is applied first.
    CHECK(close(moved(translation({1, 0, 0}) * scaling(2, 2, 2), {1, 0, 0}), {3, 0, 0}));

    const Camera camera{{4, 5, 6}, 0.7f, 0.3f};
    CHECK(std::abs(dot(camera.up(), camera.forward())) < 1e-5f && std::abs(dot(camera.up(), camera.right())) < 1e-5f);
    const Vec3 seen = moved(camera.view(), camera.position + camera.forward() * 2);
    CHECK(std::abs(seen.x) < 1e-4f && std::abs(seen.y) < 1e-4f && std::abs(seen.z + 2) < 1e-4f);
}

// The names of the maps are also the ones of the pictures of Unreal.
void names_go_both_ways() {
    for (int i = 1; i < static_cast<int>(Relief::Count); ++i) {
        const auto value = static_cast<Relief>(i);
        CHECK(relief_from(relief_name(value)) == value);
        CHECK(std::filesystem::exists(std::string("Import/surfaces/") + relief_name(value) + ".png"));
    }
    for (int i = 1; i < static_cast<int>(Glow::Count); ++i) {
        const auto value = static_cast<Glow>(i);
        if (value >= Glow::Code) CHECK(std::filesystem::exists(std::string("Import/screens/") + glow_name(value) + ".png"));
        CHECK(glow_from(glow_name(value)) == value);
    }
    for (int i = 1; i < static_cast<int>(Poster::Count); ++i) {
        const auto value = static_cast<Poster>(i);
        CHECK(poster_from(poster_name(value)) == value);
        CHECK(std::filesystem::exists(std::string("Import/posters/") + poster_name(value) + ".png"));
    }
    for (int i = 1; i < static_cast<int>(Shape::Count); ++i) CHECK(shape_from(shape_name(static_cast<Shape>(i))) == static_cast<Shape>(i));
    CHECK(!shape_from("banana") && !relief_from("banana") && !poster_from("banana"));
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

// Each recording has its words, to show them on the screen.
void voices_have_words() {
    const VoiceLines words = VoiceLines::load("Content/Data/voices.txt");
    CHECK(words.all().size() == 9);
    for (const auto& [sound, lines] : words.all()) {
        CHECK(sound.starts_with("lolo_") || sound.starts_with("hero_"));
        const auto recorded = [&](std::size_t n) { return std::filesystem::exists("Import/sounds/" + sound + "_" + std::to_string(n) + ".wav"); };
        for (std::size_t n = 1; n <= lines.size(); ++n) CHECK(recorded(n) && words.text(sound, n) == lines[n - 1]);
        CHECK(!recorded(lines.size() + 1));
        CHECK(words.text(sound, 0).empty() && words.text(sound, lines.size() + 1).empty());
    }
    CHECK(words.text("shot", 1).empty());
}

// The cars and the plants have finer models; their blocks still stop the player, without being drawn.
void outdoors_have_models() {
    const Level& level = meylan();
    std::map<std::string, int> count;
    for (const ModelPlace& place : level.outdoors) {
        ++count[place.name];
        CHECK(place.size.x > 0 && place.size.y > 0.5f && place.size.z > 0 && place.base.y < 0);
        if (place.name == "car") CHECK(place.size.x > 4 && place.size.z < 2 && std::abs(std::cos(place.yaw)) < 0.01f);
        if (place.name == "tree" || place.name == "fir") CHECK(place.size.y > 3 && place.size.y < 15);
    }
    CHECK(count["car"] == 24 && count["fir"] == 159 && count["tree"] == 37 && count["hedge"] == 6 && count.size() == 4);
    const auto hidden = [](const Box& box) { return box.hidden; };
    CHECK(std::count_if(level.outside.begin(), level.outside.end(), hidden) > 24 * 13);
    const Label& roof = level.labels.back();
    CHECK(roof.text == "Kayentis" && roof.position.y > 6.52f && roof.position.y < 6.7f && roof.color.z > roof.color.x);

    std::istringstream wrong(R"({ "classname" "outside" "looks" "car" })");
    bool refused = false;
    try {
        Level::build(MapLoader(wrong, "test").load(), Materials());
    } catch (const std::runtime_error&) {
        refused = true;
    }
    CHECK(refused);  // nothing would stop the player there
}

void looks_follow_the_game() {
    Game game(office());
    game.update({}, kStep);
    const WeaponModel quiet(game);
    CHECK(quiet.flash() == 0 && quiet.slide_back() == 0);
    const Vec3 rest = WeaponModel::rest();
    const auto now = [&](const WeaponModel& model) {
        const Mat4 at = model.moved() * translation(rest);
        return Vec3{at.m[12], at.m[13], at.m[14]};
    };
    CHECK(dot(now(quiet) - rest, now(quiet) - rest) < 1e-6f);
    Controls shoot;
    shoot.shoot = true;
    game.update(shoot, kStep);
    const WeaponModel shot(game);
    CHECK(shot.flash() > 0 && shot.slide_back() > 0.5f);
    CHECK(now(shot).z > rest.z + 0.03f && now(shot).y > rest.y);  // backwards and up

    CHECK(CharacterModel::lolo(Lolo(), false, true).face() && !CharacterModel::lolo(Lolo(), false, false).face());
    CHECK(!CharacterModel::hacker(Hacker()).face() && !CharacterModel::hacker(Hacker()).boxes().empty());

    const Mission mission(meylan());
    CHECK(!VehicleModel::truck(mission.truck()).parts().empty());
    const Arrival arrival({0, 0, 0}, 0, 30);
    CHECK(!VehicleModel::helicopter(arrival).parts().empty());
    CHECK(VehicleModel::parachute(Arrival(), {}).parts().empty());  // on the ground
}

}  // namespace

int main() {
    matrices_move_points();
    names_go_both_ways();
    looks_follow_the_game();
    voices_have_words();
    outdoors_have_models();
    dice_are_fair();
    routes_turn_aside();
    stories_are_different();
    truck_comes_and_goes();
    player_lands_and_enters();
    lolo_hides_and_punches();
    sounds_follow_the_story();
    landscape_surrounds_the_place();
    models_replace_blocks();
    furniture_is_bevelled();
    materials_have_a_surface();
    scenery_is_not_solid();
    lights_stay_in_their_room();
    rooms_are_lit();
    weapon_moves_with_the_player();
    lolo_alone_is_kidnapped();
    lolo_is_set_free_and_goes_home();
    lolo_is_saved_after_all_the_waves();
    hackers_are_hit();
    texts_are_read();
    map_is_read();
    map_mistakes_are_told();
    level_needs_a_start_and_a_target();
    ray_meets_box();
    player_stands_and_jumps();
    player_stays_in_the_office();
    player_climbs_the_stairs();
    player_does_not_climb_furniture();
    shots_hit_or_leave_a_mark();
    std::printf(failures ? "%d check(s) failed\n" : "All tests passed\n", failures);
    return failures ? 1 : 0;
}
