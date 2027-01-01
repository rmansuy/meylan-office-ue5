#include "game/character.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "game/archive.h"
#include "game/box.h"

namespace {

constexpr float kTurnPerMetre = 5.0f;  // radians

}  // namespace

Character::Character(const NavGrid& grid, int point, float yaw)
    : feet_(grid.position(point)), point_(point), yaw_(yaw) {}

template <typename Next>
bool Character::go(const NavGrid& grid, float distance, Next next_after) {
    while (true) {
        const Vec3 way = grid.position(point_) - feet_;
        const float length = std::sqrt(dot(way, way));
        if (length > distance) {
            const float wanted = std::atan2(way.x, -way.z);
            const float turn = std::remainder(wanted - yaw_, 2 * std::numbers::pi_v<float>);
            yaw_ += std::clamp(turn, -kTurnPerMetre * distance, kTurnPerMetre * distance);
            feet_ = feet_ + way * (distance / length);
            walked_ += distance;
            return false;
        }
        feet_ = grid.position(point_);
        walked_ += length;
        distance -= length;
        const int next = next_after(point_);
        if (next == point_) return true;
        point_ = next;
    }
}

bool Character::walk(const NavGrid& grid, const NavGrid::Field& field, float distance) {
    return go(grid, distance, [&](int point) { return grid.next(point, field); });
}

bool Character::follow(const NavGrid& grid, std::vector<int>& points, float distance) {
    return go(grid, distance, [&](int point) {
        if (points.empty()) return point;
        const int next = points.back();
        points.pop_back();
        return next;
    });
}

void Character::look_at(Vec3 place) {
    const Vec3 way = place - feet_;
    if (way.x != 0 || way.z != 0) yaw_ = std::atan2(way.x, -way.z);
}

std::optional<float> Character::head_hit(Vec3 origin, Vec3 direction, float size, float lower) const {
    return Box{feet_ + Vec3{-0.17f, 1.45f - lower, -0.17f} * size, feet_ + Vec3{0.17f, 1.85f - lower, 0.17f} * size, {}}.hit_by_ray(origin, direction);
}

std::optional<float> Character::body_hit(Vec3 origin, Vec3 direction, float size, float lower) const {
    return Box{feet_ + Vec3{-0.3f, 0, -0.3f} * size, feet_ + Vec3{0.3f, 1.45f - lower, 0.3f} * size, {}}.hit_by_ray(origin, direction);
}

void Character::sync(Archive& data) {
    data.sync(feet_);
    data.sync(yaw_);
    data.sync(walked_);
}
