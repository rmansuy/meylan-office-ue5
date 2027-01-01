#include "game/acoustics.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kRoof = 8;       // metres: higher, it is the sky
constexpr float kFar = 30;       // metres
constexpr float kHall = 6;       // metres to the walls, on average
constexpr int kDirections = 12;
constexpr float kLow = 1.8f;     // metres: a sound goes over the furniture that is lower
constexpr float kFloor = 2.0f;   // metres: a floor is wider than that
constexpr float kThin = 0.35f;   // metres: a piece of wall above or below a window
constexpr float kThick = 0.6f;   // metres: closer than that, two boxes are the same wall
constexpr float kOneWall = 0.6f;

float free_way(const std::vector<Box>& walls, Vec3 from, Vec3 way, float far) {
    for (const Box& wall : walls)
        if (const auto hit = wall.hit_by_ray(from, way); hit && *hit < far) far = *hit;
    return far;
}

bool stops(const Box& box) {
    const Vec3 size = box.max - box.min;
    const float thin = std::min(size.x, size.z), wide = std::max(size.x, size.z);
    return box.glass || size.y > kLow || (thin > kFloor && size.y < 0.6f) || (thin < kThin && wide > kLow);
}

}  // namespace

Acoustics::Place Acoustics::around(const std::vector<Box>& walls, Vec3 ears) {
    if (free_way(walls, ears, {0, 1, 0}, kRoof) >= kRoof) return Place::Outside;
    float sum = 0;
    for (int i = 0; i < kDirections; ++i) {
        const float angle = 6.2831853f * (static_cast<float>(i) + 0.5f) / kDirections;
        sum += free_way(walls, ears, {std::sin(angle), 0, std::cos(angle)}, kFar);
    }
    return sum / kDirections > kHall ? Place::Hall : Place::Room;
}

float Acoustics::muffled(const std::vector<Box>& walls, Vec3 from, Vec3 ears) {
    const Vec3 way = ears - from;
    const float away = std::sqrt(dot(way, way));
    if (away < 0.5f) return 0;
    std::vector<float> met;
    for (const Box& wall : walls)
        if (stops(wall))
            if (const auto hit = wall.hit_by_ray(from, way * (1 / away)); hit && *hit < away) met.push_back(*hit);
    std::sort(met.begin(), met.end());
    float muffled = 0, last = -kFar;
    for (const float at : met) {
        if (at - last > kThick) muffled += kOneWall;
        last = at;
    }
    return std::min(muffled, 1.0f);
}
