#pragma once

#include <map>
#include <string>

#include "core/vec3.h"
#include "game/shape.h"
#include "game/surface.h"

struct Material {
    Vec3 color;
    bool tiled = false;  // carpet tiles drawn on the surface
    Surface surface = {};
    bool glass = false;  // seen through, but solid
    bool panels = false;  // ceiling panels drawn below
    Shape shape = Shape::Box;
    float round = 0;  // metres: radius of the edges of a Shape::Round
};

// The materials a map can use, read from a text file: "name red green blue [options]".
// The options are explained at the top of data/materials.txt.
class Materials {
public:
    static Materials load(const std::string& path);  // throws std::runtime_error

    // An unknown name gives a bright pink, easy to notice in the game.
    Material find(const std::string& name) const;

private:
    std::map<std::string, Material> by_name_;
};
