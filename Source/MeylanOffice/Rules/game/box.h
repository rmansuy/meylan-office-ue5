#pragma once

#include <optional>

#include "core/vec3.h"
#include "game/shape.h"
#include "game/surface.h"

// A box aligned with the axes: a wall, a piece of furniture, a target.
struct Box {
    Vec3 min, max;
    Vec3 color;
    bool tiled = false;  // carpet tiles drawn on the surface
    Surface surface = {};
    bool glass = false;  // seen through, but solid
    bool panels = false;  // ceiling panels drawn below
    float bevel = 0;      // metres, only for the look: of the cut edges of a Box, of the edges of a Round
    Shape shape = Shape::Box;
    bool hidden = false;  // solid, but a model is drawn in its place

    // The same box with round edges of this radius, in metres, or less if it is too thin for it.
    Box rounded(float radius) const;

    // Whether the box shares some space with the one going from other_min to other_max.
    bool overlaps(Vec3 other_min, Vec3 other_max) const;

    // Distance along the ray to the box, if the ray hits it (direction of length 1).
    std::optional<float> hit_by_ray(Vec3 origin, Vec3 direction) const;
};
