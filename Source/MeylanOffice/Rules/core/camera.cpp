#include "core/camera.h"

#include <cmath>

Vec3 Camera::forward() const {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}

Vec3 Camera::right() const { return {std::cos(yaw), 0, std::sin(yaw)}; }

Vec3 Camera::up() const { return cross(right(), forward()); }

Mat4 Camera::view() const {
    const Vec3 r = right(), u = up(), f = forward();
    return {{r.x, u.x, -f.x, 0, r.y, u.y, -f.y, 0, r.z, u.z, -f.z, 0, -dot(r, position),
             -dot(u, position), dot(f, position), 1}};
}
