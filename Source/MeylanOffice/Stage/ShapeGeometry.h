#pragma once

#include <vector>

#include "core/vec3.h"
#include "game/shape.h"

// The triangles of one shape, in a cube of side 1 centred on 0, to be stretched to the size of each
// block. Cylinders, tubes and cones are made along y.
class ShapeGeometry {
public:
    struct Corner {
        Vec3 position, normal;
        Vec3 shift;  // how the bevel or the round edges move it, for one metre of radius
    };

    // bevelled: only for Shape::Box, with flat cut edges.
    static const std::vector<Corner>& corners(Shape shape, bool bevelled = false);
};
