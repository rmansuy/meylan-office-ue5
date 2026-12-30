#pragma once

#include <vector>

#include "core/vec3.h"
#include "game/level.h"

// The land around the place of the game, made of triangles: flat near the middle, then hills,
// forests and mountains with snow, lower along a valley that goes from the south-west to the
// north-east. Only drawn: nobody walks there.
class Landscape {
public:
    // middle: on the ground. flat: how far the ground stays flat around it, in metres.
    Landscape(Vec3 middle, float flat) : middle_(middle), flat_(flat) {}

    float height(float x, float z) const;        // above the ground of the middle, at this place of the level
    std::vector<ModelVertex> triangles() const;  // from the end of the flat ground to kFar

    static constexpr float kFar = 3200;  // metres

private:
    Vec3 color(float height, Vec3 normal, float shade) const;

    Vec3 middle_;
    float flat_;
};
