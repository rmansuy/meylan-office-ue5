#pragma once

#include "core/mat4.h"
#include "core/vec3.h"

// Where the player's eyes are and where they look. Angles in radians; yaw 0 looks towards -Z.
struct Camera {
    Vec3 position;
    float yaw = 0;
    float pitch = 0;

    Vec3 forward() const;
    Vec3 right() const;
    Vec3 up() const;
    Mat4 view() const;
};
