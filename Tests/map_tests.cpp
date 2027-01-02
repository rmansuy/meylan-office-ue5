// Reading a map, and what the map of the office holds.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "game/building.h"
#include "game/daylight.h"
#include "game/landscape.h"
#include "game/map_loader.h"
#include "game/materials.h"
#include "looks/sky_life.h"
#include "support.h"
#include "tests.h"

namespace {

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

void level_needs_a_start() {
    const std::string start = "{\n\"classname\" \"info_player_start\"\n\"origin\" \"64 128 32\"\n\"angle\" \"0\"\n}\n";
    const auto refused = [](const std::string& text) {
        try {
            Level::build(read_map(text), {});
            return false;
        } catch (const std::runtime_error&) {
            return true;
        }
    };
    CHECK(refused(""));
    CHECK(refused(start + start));
    CHECK(refused(start + "{\n\"classname\" \"lolo\"\n\"origin\" \"0 0 0\"\n}\n"));  // nobody would come for Lolo

    const Level level = Level::build(read_map(start), {});
    CHECK(level.player_start.x == 1 && level.player_start.y == 0.5f && level.player_start.z == -2);
    CHECK(std::abs(level.player_yaw - 1.5708f) < 0.001f);  // east is to the right of north
}

void texts_are_read() {
    const std::string text =
        "{\n\"classname\" \"floor_text\"\n\"origin\" \"64 0 0\"\n\"angle\" \"90\"\n"
        "\"text\" \"SERVER\\nROOM\"\n\"size\" \"32\"\n\"color\" \"1 0.5 0\"\n}\n";
    const std::string others =
        "{\n\"classname\" \"info_player_start\"\n\"origin\" \"0 0 0\"\n}\n";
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

void materials_have_a_surface() {
    const Materials materials = Materials::load("Content/Data/materials.txt");
    const Material wood = materials.find("wood");
    CHECK(wood.surface.relief == Relief::Wood && !wood.tiled);
    CHECK(wood.surface.roughness > 0.44f && wood.surface.roughness < 0.46f);
    // Only the wood has a grain: metal and plastic are plain.
    for (const char* plain : {"metal", "dark", "white", "ceiling"}) CHECK(materials.find(plain).surface.relief == Relief::None);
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

// The surroundings are only drawn; the furniture and the panes are solid.
// What the neighbours look like: every style has its floors, its windows and its entrance, and stays in its place.
void buildings_have_floors_and_an_entrance() {
    for (Building::Style style : {Building::Style::Brick, Building::Style::Ribbon, Building::Style::Fins}) {
        const Vec3 base{40, -0.3f, 10}, size{24, 11.6f, 14};
        const Building building(base, size, 3, {0.6f, 0.4f, 0.3f}, style);
        CHECK(building.floors() == 4);
        std::size_t dark = 0, before = 0;
        for (const Box& box : building.blocks()) {
            for (int axis = 0; axis < 3; ++axis) CHECK(box.min[axis] < box.max[axis]);
            CHECK(box.min.x > base.x - 13.6f && box.max.x < base.x + 13.6f && box.min.z > base.z - 8.6f && box.max.z < base.z + 9.1f);
            CHECK(box.min.y >= base.y - 0.001f && !box.glass);
            dark += box.surface.roughness < 0.12f;
            before += box.max.z > base.z + 8.6f;  // the roof of the entrance, to the south
        }
        CHECK(dark > 60 && before > 2);
        const Building again(base, size, 3, {0.6f, 0.4f, 0.3f}, style);
        CHECK(again.blocks().size() == building.blocks().size());
    }
    try {
        Building::style("castle");
        CHECK(false);
    } catch (const std::runtime_error&) {
    }
}

void scenery_is_not_solid() {
    const Level& level = meylan();
    CHECK(!level.scenery.empty());
    CHECK(std::any_of(level.boxes.begin(), level.boxes.end(), [](const Box& box) { return box.glass; }));
    CHECK(std::none_of(level.scenery.begin(), level.scenery.end(), [](const Box& box) { return box.glass; }));
    // The lawn goes much farther than the walls: it must not be among the solid blocks.
    CHECK(std::all_of(level.boxes.begin(), level.boxes.end(), [](const Box& box) { return std::abs(box.min.x) < 23; }));
    CHECK(std::any_of(level.outside.begin(), level.outside.end(), [](const Box& box) { return box.max.x > 100; }));
}

// From every named room of the office, a lamp is in sight.
void rooms_are_lit() {
    const Level& level = meylan();
    const std::vector<Box> solids = level.solids();
    std::vector<Vec3> lamps;
    for (const auto* boxes : {&level.boxes, &level.scenery})
        for (const Box& box : *boxes)
            if (box.surface.glow == Glow::Lamp || box.surface.glow == Glow::Led)
                lamps.push_back({(box.min.x + box.max.x) / 2, box.min.y - 0.02f, (box.min.z + box.max.z) / 2});
    CHECK(lamps.size() > 20);
    const auto sees = [&](Vec3 from, Vec3 to) {
        const float far = std::sqrt(dot(to - from, to - from));
        return std::none_of(solids.begin(), solids.end(), [&](const Box& box) {
            const auto wall = box.glass ? std::nullopt : box.hit_by_ray(from, (to - from) * (1 / far));
            return wall && *wall < far;
        });
    };
    for (const Label& label : level.labels) {
        if (label.text == "ENTRANCE" || label.text == "IN" || label.text == "OUT" || label.text == "EMERGENCY EXIT" || label.position.y > 9) continue;  // outside, or on the roof
        const Vec3 eyes = label.position + Vec3{0, 1.6f, 0};
        CHECK(std::any_of(lamps.begin(), lamps.end(), [&](Vec3 lamp) { return sees(eyes, lamp); }));
    }
    for (Glow glow : {Glow::Code, Glow::Desktop, Glow::Alert})
        CHECK(std::any_of(level.boxes.begin(), level.boxes.end(), [&](const Box& box) { return box.surface.glow == glow; }));
    // Signs show the way out: on both floors, in the stairs, and outside.
    CHECK(std::count_if(level.scenery.begin(), level.scenery.end(), [](const Box& box) { return box.surface.glow == Glow::Exit; }) == 5);
}

// How far one can go from here before a wall, at the height of the chest.
float free_way(const Level& level, Vec3 from, Vec3 direction) {
    float way = 100;
    for (const Box& box : level.boxes)
        if (const auto wall = box.hit_by_ray(from, direction)) way = std::min(way, *wall);
    return way;
}

// Two players can pass each other in the corridors and in the stairs.
void ways_are_wide() {
    const Level& level = meylan();
    const auto wide = [&](Vec3 at) { return free_way(level, at, {0, 0, 1}) + free_way(level, at, {0, 0, -1}); };
    for (float x : {10.5f, 12.0f, 15.0f}) CHECK(wide({x, 7.8f, -2.8f}) > 2.2f);  // to OISANS, BERARDE and the CEO
    for (float x : {10.5f, 12.0f, 15.0f}) CHECK(wide({x, 4.5f, -3.0f}) > 1.9f);  // below
    for (float z : {-1.2f, 0.9f}) CHECK(wide({7.5f, 3.0f, z}) > 1.9f);           // the stairs of the hall
    for (float z : {-1.2f, 0.3f}) CHECK(wide({-15.0f, 3.0f, z}) > 1.35f);        // those of the emergency exit
}

// No wall, rail or skirting board touches the next one only by an edge: the light would come through the corner.
void corners_are_closed() {
    const Level& level = meylan();
    constexpr int kWide = 2900, kDeep = 1400;  // cells of one unit of the map
    const auto cell = [](float metres, int half) { return static_cast<int>(std::lround(metres * 64)) + half; };
    const auto open_corners = [&](const std::vector<Box>& boxes, float height, float thin) {
        std::vector<char> solid(static_cast<std::size_t>(kWide) * kDeep);
        for (const Box& box : boxes) {
            const Vec3 size = box.max - box.min;
            if (box.min.y > height || box.max.y <= height || box.hidden || box.shape != Shape::Box || box.bevel > 0) continue;
            if (std::min(size.x, size.z) > thin || size.y < 0.09f) continue;
            for (int z = std::max(0, cell(box.min.z, kDeep / 2)); z < std::min(kDeep, cell(box.max.z, kDeep / 2)); ++z)
                for (int x = std::max(0, cell(box.min.x, kWide / 2)); x < std::min(kWide, cell(box.max.x, kWide / 2)); ++x) solid[static_cast<std::size_t>(z) * kWide + x] = 1;
        }
        int open = 0;
        for (std::size_t i = 0; i + kWide + 1 < solid.size(); ++i)
            open += solid[i] == solid[i + kWide + 1] && solid[i + 1] == solid[i + kWide] && solid[i] != solid[i + 1];
        return open;
    };
    for (float height : {0.5f, 1.6f, 3.7f, 4.7f, 6.1f, 7.0f, 7.8f, 9.2f}) CHECK(open_corners(level.boxes, height, 1) == 0);
    for (float height : {3.3f, 6.55f}) CHECK(open_corners(level.scenery, height, 0.02f) == 0);  // the skirting boards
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
    CHECK(hidden > 400 && level.models.size() > 100000 && level.models.size() % 3 == 0);
    for (const ModelVertex& v : level.models) {
        CHECK(std::abs(dot(v.normal, v.normal) - 1) < 0.01f);
        bool inside = true;
        for (int axis = 0; axis < 3; ++axis) inside = inside && v.position[axis] > low[axis] - 0.01f && v.position[axis] < high[axis] + 0.01f;
        outside += !inside;
    }
    // The furniture one by one: the corners of each piece are together, in its room.
    CHECK(level.furniture.size() > 300);
    std::map<std::string, int> fine;  // what only has a model for the engine
    for (const ModelPlace& place : level.furniture) {
        if (place.count == 0) {
            ++fine[place.name];
            continue;
        }
        CHECK(place.first + place.count <= level.models.size());
        const bool sideways = std::abs(std::sin(place.yaw)) > 0.5f;
        const float wide = sideways ? place.size.z : place.size.x, deep = sideways ? place.size.x : place.size.z;
        bool fits = true;
        for (std::size_t i = place.first; i < place.first + place.count; ++i) {
            const Vec3 p = level.models[i].position - place.base;
            fits = fits && std::abs(p.x) < wide / 2 + 0.01f && std::abs(p.z) < deep / 2 + 0.01f && p.y > -0.01f && p.y < place.size.y + 0.01f;
        }
        CHECK(fits);
    }
    CHECK(fine["clock"] > 8 && fine["camera"] > 4 && fine["extinguisher"] > 10 && fine["stationery"] > 20 && fine["drawers"] > 15 &&
          fine["monitor"] == 72 && fine["serverRack"] == 13 && fine["tv"] == 22 && fine.size() == 8);

    CHECK(outside == 0 && level.land);  // only the land goes further than the blocks of the map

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

// Windows and street lamps for the night, and what flies around before.
void evening_has_its_lights() {
    const Level& level = meylan();
    CHECK(level.street_lamps.size() == 13);
    CHECK(level.night_lights.size() > 100 + level.street_lamps.size());
    for (const Box& light : level.night_lights) CHECK(light.surface.glow == Glow::Lamp);
    for (const Vec3& lamp : level.street_lamps) CHECK(lamp.y > 3.3f && lamp.y < 6);
    for (float seconds : {0.0f, 50.0f, 400.0f}) {
        const SkyLife life(seconds, 0);
        CHECK(life.parts().size() == 2 * SkyLife::kBirds + SkyLife::kGliders);
        for (const SkyLife::Part& part : life.parts()) CHECK(part.placement.m[13] > 12);  // above the roof
    }
    CHECK(SkyLife(50, Daylight::kDusk).parts().empty());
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
    CHECK(count["car"] == 39 && count["fir"] == 159 && count["tree"] == 37 && count["hedge"] == 6 && count["street_lamp"] == 13 && count["bin"] == 2 && count.size() == 6);
    const auto hidden = [](const Box& box) { return box.hidden; };
    CHECK(std::count_if(level.outside.begin(), level.outside.end(), hidden) > 39 * 13);
    const Label& roof = level.labels.back();
    CHECK(roof.text == "Kayentis" && roof.position.y > 9.77f && roof.position.y < 9.95f && roof.color.z > roof.color.x);

    std::istringstream wrong(R"({ "classname" "outside" "looks" "car" })");
    bool refused = false;
    try {
        Level::build(MapLoader(wrong, "test").load(), Materials());
    } catch (const std::runtime_error&) {
        refused = true;
    }
    CHECK(refused);  // nothing would stop the player there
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

    const Landscape::Mesh mesh = land.mesh();
    const std::size_t count = mesh.places.size();
    CHECK(mesh.triangles.size() > 300000 && mesh.triangles.size() % 3 == 0);
    CHECK(mesh.normals.size() == count && mesh.open.size() == count && mesh.woods.size() == count);
    float lowest = 1, highest = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const Vec3 normal = mesh.normals[i], place = mesh.places[i];
        CHECK(normal.y > 0 && std::abs(dot(normal, normal) - 1) < 0.01f);
        CHECK(std::hypot(place.x - 10, place.z + 5) > 99);
        lowest = std::min(lowest, mesh.open[i]);
        highest = std::max(highest, mesh.open[i]);
    }
    CHECK(lowest >= 0 && lowest < 0.2f && highest <= 1 && highest > 0.8f);  // there are ravines and ridges
    const auto trees = land.trees();
    CHECK(trees.size() > 500 && trees.size() < 15000);
    for (const Landscape::Tree& tree : trees) {
        CHECK(tree.tall >= 7 && tree.tall <= 15);
        CHECK(std::abs(tree.foot.y - 2 - land.height(tree.foot.x, tree.foot.z)) < 0.01f);
        const float away = std::hypot(tree.foot.x - 10, tree.foot.z + 5);
        CHECK(away > 110 && away <= Landscape::kTrees);
    }
    for (int corner : mesh.triangles) CHECK(corner >= 0 && static_cast<std::size_t>(corner) < count);
}

}  // namespace

void map_tests() {
    map_is_read();
    map_mistakes_are_told();
    level_needs_a_start();
    texts_are_read();
    materials_have_a_surface();
    names_go_both_ways();
    buildings_have_floors_and_an_entrance();
    scenery_is_not_solid();
    rooms_are_lit();
    ways_are_wide();
    corners_are_closed();
    furniture_is_bevelled();
    models_replace_blocks();
    outdoors_have_models();
    evening_has_its_lights();
    landscape_surrounds_the_place();
}
