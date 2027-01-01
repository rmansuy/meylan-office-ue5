#pragma once

#include <vector>

#include "core/vec3.h"

// The head of Lolo, in the shape of the picture of the face: its outline is the one of the picture, and
// the nose, the eyes, the mouth and the chin stand where they are drawn. Looks towards -Z, the feet at 0.
class HeadModel {
public:
    struct Corner {
        Vec3 position, normal;
        float u, v;  // in the picture, from its top left
    };

    static const std::vector<Corner>& triangles();

    // The skin at this height, from 0 at the top to 1 at the bottom, and around: 0 in front, then towards the right of the picture.
    static Vec3 skin(float down, float around);
};
