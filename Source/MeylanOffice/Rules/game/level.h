#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/vec3.h"
#include "game/box.h"
#include "game/fragile.h"
#include "game/label.h"
#include "game/landscape.h"
#include "game/map_loader.h"
#include "game/materials.h"
#include "game/model_library.h"
#include "game/pickup.h"

// A corner of a triangle of a model, in its place in the level.
struct ModelVertex {
    Vec3 position, normal, color;
    Surface surface;
};

// Where a piece of furniture with a model, a car or a tree stands, for the ones who have a finer model of it.
struct ModelPlace {
    std::string name;
    Vec3 base;               // in the middle, on the ground
    Vec3 size;               // of the room it fills, before it is turned: its front looks east (+x)
    float yaw = 0;           // radians, to the left
    std::size_t first = 0, count = 0;  // its corners in Level::models
    Vec3 color;              // of its first block
};

// An axe that somebody may take: it stands on the floor, against a wall.
struct AxePlace {
    Vec3 base;
    float yaw = 0;  // away from the wall
};

// The place where the game happens: all that is solid in it is a box.
class Level {
public:
    // Reads a map, with the materials.txt file and the models folder next to it. Throws std::runtime_error.
    std::uint32_t fingerprint = 0;  // of the file: two computers that play together need the same
    static Level load(const std::string& path);
    // models: where the furniture with a "model" finds it; without it, such furniture is refused.
    static Level build(const std::vector<MapEntity>& entities, const Materials& materials, ModelLibrary* models = nullptr);

    std::vector<Box> boxes;    // solid: walls and furniture: they stop the player and the shots
    std::vector<ModelVertex> models;  // only drawn: the furniture that has a model, in place of its blocks
    std::vector<ModelPlace> furniture;  // the same furniture, one by one
    std::vector<Box> outside;  // solid too, but around the building: not a part of its rooms
    std::vector<Box> scenery;  // only drawn: the decoration
    std::vector<Fragile> fragiles;     // what breaks, among the boxes, the scenery and the furniture
    std::vector<ModelPlace> outdoors;  // the cars and the plants that have a finer model: their blocks are hidden
    std::vector<Box> night_lights;     // only at night: windows of the neighbours, street lamps
    std::vector<Vec3> street_lamps;    // where their light comes from
    std::optional<Landscape> land;     // around all this, if the map has one
    std::vector<Label> labels;
    std::optional<Vec3> lolo;          // the one to protect, if the map tells this story
    float lolo_yaw = 0;
    std::vector<Vec3> hiding_places;   // for Lolo
    std::optional<Vec3> back_door;     // some hackers go by it
    std::optional<AxePlace> axe;       // for the player, well hidden
    std::optional<AxePlace> lolo_axe;  // for Lolo only
    std::vector<PickupPlace> pickups;  // what helps the player
    std::vector<PickupPlace> weapons;  // the same, only in a deathmatch
    std::vector<Vec3> truck_path;      // of the hackers; the last point is where they park
    std::vector<Box> walk_areas;       // where Lolo and the hackers may go, seen from above; empty: everywhere
    Vec3 player_start;         // between the feet
    float player_yaw = 0;
    float player_drop = 0;     // the player comes by parachute, from this height in metres; 0: already there

    std::vector<Box> solids() const;  // boxes and outside
};
