#pragma once

#include <array>

#include "core/vec3.h"

// 4x4 matrix stored column by column.
struct Mat4 {
    std::array<float, 16> m{};
};

Mat4 operator*(const Mat4& a, const Mat4& b);
Mat4 translation(Vec3 by);
Mat4 rotation_x(float angle);  // from Y towards Z
Mat4 rotation_y(float angle);
Mat4 rotation_z(float angle);  // from X towards Z: a yaw
Mat4 scaling(float x, float y, float z);
