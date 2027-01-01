#pragma once

#include <random>
#include <string>
#include <vector>

#include "core/vec3.h"
#include "game/box.h"

// A building of the neighbours, only to be seen from the outside: floors of windows, an entrance,
// and what stands on a roof. The same place always gives the same building.
class Building {
public:
    enum class Style {
        Brick,   // one window after the other in a wall of bricks
        Ribbon,  // lines of windows between bands of concrete
        Fins,    // large windows between white slabs and thin blades, with balconies
    };

    // Throws std::runtime_error if there is no such style.
    static Style style(const std::string& name);

    // base: in the middle, on the ground; size: from east to west, up, and from north to south;
    // front: the side of the entrance, in quarter turns to the left from the east.
    Building(Vec3 base, Vec3 size, int front, Vec3 color, Style style);

    const std::vector<Box>& blocks() const { return blocks_; }
    const std::vector<Box>& lit() const { return lit_; }  // the windows with a light behind, at night
    int floors() const { return floors_; }

private:
    struct Paint {
        Vec3 color;
        Surface surface;
    };
    // One of the four sides: along goes from its middle to the right seen from the outside.
    struct Side {
        Vec3 middle, right, out;
        float half;  // of its length
        bool front;
    };
    struct Span {
        float from, to;
    };

    void add(const Side& side, Span along, Span up, Span out, const Paint& paint);
    void add_box(Vec3 center, Vec3 size, const Paint& paint);  // center: from the base
    void add_side(const Side& side);
    void add_window(const Side& side, Span along, Span up, int panes, const Paint& frame);
    void add_entrance(const Side& side, Span along);
    void add_balcony(const Side& side, Span along, float up);
    void add_roof();
    float random(float from, float to);

    static const Paint kFrame, kDark, kMetal, kStone, kWhite, kWood, kGravel, kLight;

    Vec3 base_, size_;
    Style style_;
    Paint wall_;
    int floors_;
    float storey_, roof_;
    std::mt19937 dice_;
    std::vector<Box> blocks_;
    std::vector<Box> lit_;
};
