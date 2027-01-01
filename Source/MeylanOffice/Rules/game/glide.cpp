#include "game/glide.h"

#include <cmath>
#include <numbers>

namespace {

constexpr float kJump = 3.0f;  // metres: further, they are there at once

}  // namespace

Glide::Glide(Vec3 from, float from_yaw, Vec3 to, float to_yaw)
    : from_(from), to_(to), from_yaw_(from_yaw), turn_(std::remainder(to_yaw - from_yaw, 2 * std::numbers::pi_v<float>)) {
    const Vec3 way = to - from;
    if (dot(way, way) < kJump * kJump) return;
    from_ = to;
    from_yaw_ = to_yaw;
    turn_ = 0;
}
