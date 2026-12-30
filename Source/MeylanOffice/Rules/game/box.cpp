#include "game/box.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

bool Box::overlaps(Vec3 other_min, Vec3 other_max) const {
    for (int axis = 0; axis < 3; ++axis)
        if (other_max[axis] <= min[axis] || other_min[axis] >= max[axis]) return false;
    return true;
}

std::optional<float> Box::hit_by_ray(Vec3 origin, Vec3 direction) const {
    float enter = 0;
    float leave = std::numeric_limits<float>::infinity();
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(direction[axis]) < 1e-8f) {
            if (origin[axis] < min[axis] || origin[axis] > max[axis]) return std::nullopt;
            continue;
        }
        float t1 = (min[axis] - origin[axis]) / direction[axis];
        float t2 = (max[axis] - origin[axis]) / direction[axis];
        if (t1 > t2) std::swap(t1, t2);
        enter = std::max(enter, t1);
        leave = std::min(leave, t2);
        if (enter > leave) return std::nullopt;
    }
    return enter;
}

Box Box::rounded(float radius) const {
    const Vec3 size = max - min;
    Box round = *this;
    round.shape = Shape::Round;
    round.bevel = std::min(radius, std::min({size.x, size.y, size.z}) * 0.45f);
    return round;
}
